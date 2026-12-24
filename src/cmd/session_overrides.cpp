#include <algorithm>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cmd/edit_support.hpp"
#include "cmd/session.hpp"
#include "core/dimension_fields.hpp"
#include "core/pure_expression.hpp"
#include "core/reference.hpp"

// set!, unset!, hide and show (D53, D55): overrides and hides that a model keeps
// for the shapes and parameters of its submodels, at any depth. Targets are
// stored as paths of ids; the label is the names joined by dots.
namespace ultrasimple::cmd {
namespace {

std::vector<std::string> split_dots(const std::string& text) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (;;) {
        const std::size_t dot = text.find('.', start);
        if (dot == std::string::npos) {
            parts.push_back(text.substr(start));
            return parts;
        }
        parts.push_back(text.substr(start, dot - start));
        start = dot + 1;
    }
}

std::string join_from(const std::vector<std::string>& parts, std::size_t begin) {
    std::string result;
    for (std::size_t i = begin; i < parts.size(); ++i) {
        if (i > begin) {
            result += '.';
        }
        result += parts[i];
    }
    return result;
}

enum class Kind { Parameter, Shape, ShapeField };

// A path typed by the user, translated to ids.
struct Resolved {
    core::Uuid instance;         // the submodel of this model that the path starts with
    core::Reference target;      // ids below that instance, and a field name for a dimension
    std::string label;           // the names after the first one, joined by dots
    Kind kind{Kind::Parameter};
    std::string file;            // the file that defines the target, for messages
    std::string expression;      // the target's expression in that file; empty for a shape
};

// The names of the fields of a shape type, in their order: "width, height, depth".
std::string field_list(core::PrimitiveType type) {
    static const char* const kCandidates[] = {"width",  "height",        "depth",
                                              "radius", "bottom_radius", "top_radius"};
    std::vector<std::pair<std::size_t, std::string>> found;
    for (const char* name : kCandidates) {
        const std::optional<std::size_t> index = core::dimension_field_index(type, name);
        if (index.has_value()) {
            found.emplace_back(*index, name);
        }
    }
    std::sort(found.begin(), found.end());
    std::vector<std::string> names;
    for (const auto& item : found) {
        names.push_back(item.second);
    }
    return joined(names, ", ");
}

// Translates "leg.foot.width" (names) to ids by walking down through the files
// of the submodels. `as_typed` is the whole path for messages; `not_submodel_hint`
// is added when the first name is not a submodel.
Resolved resolve_path(const core::Document& document, core::ChildSource* children,
                      const std::vector<std::string>& names, const std::string& as_typed,
                      const std::string& not_submodel_hint) {
    const core::Uuid instance_id = document.resolve_or_throw(names.front());
    const core::Submodel* instance = document.submodel(instance_id);
    if (instance == nullptr) {
        throw EditError("'" + names.front() + "' is a " + kind_label(document, instance_id) +
                        ", not a submodel, so '" + as_typed +
                        "' does not lead into a child model" + not_submodel_hint);
    }
    if (children == nullptr) {
        throw EditError("this model has no file, so the files of its submodels cannot be read");
    }

    Resolved result;
    result.instance = instance_id;
    result.label = join_from(names, 1);

    core::LoadedChild loaded = children->load(*instance);
    if (!loaded.ok()) {
        throw EditError("submodel '" + names.front() + "' is unresolved (" + loaded.problem + ")");
    }
    std::shared_ptr<const core::Document> scope = loaded.document;
    std::shared_ptr<core::ChildSource> scope_source = loaded.source;
    std::string where = loaded.file_label;

    std::vector<core::Reference::Segment> segments;
    for (std::size_t i = 1; i < names.size(); ++i) {
        const bool last = i + 1 == names.size();
        core::Uuid id;
        try {
            id = scope->resolve_or_throw(names[i]);
        } catch (const std::exception& error) {
            throw EditError(where + ": " + error.what());
        }

        if (const core::Submodel* inner = scope->submodel(id)) {
            if (last) {
                throw EditError("'" + as_typed +
                                "' is a submodel; name a parameter or a shape inside it");
            }
            if (scope_source == nullptr) {
                throw EditError(where + ": the submodel '" + names[i] + "' cannot be read");
            }
            segments.push_back(core::Reference::Segment::make_identity(id));
            loaded = scope_source->load(*inner);
            if (!loaded.ok()) {
                throw EditError("submodel '" + names[i] + "' in " + where + " is unresolved (" +
                                loaded.problem + ")");
            }
            scope = loaded.document;
            scope_source = loaded.source;
            where = loaded.file_label;
            continue;
        }

        if (const core::Parameter* parameter = scope->parameter(id)) {
            if (!last) {
                throw EditError("'" + names[i] + "' is a parameter of " + where +
                                " and has nothing inside it");
            }
            segments.push_back(core::Reference::Segment::make_identity(id));
            result.kind = Kind::Parameter;
            result.expression = parameter->source();
            break;
        }

        if (const core::Shape* shape = scope->shape(id)) {
            if (last) {
                segments.push_back(core::Reference::Segment::make_identity(id));
                result.kind = Kind::Shape;
                break;
            }
            if (i + 2 != names.size()) {
                throw EditError("'" + names[i] + "' is a shape of " + where +
                                "; only a field name can follow it");
            }
            const std::string& field = names[i + 1];
            const std::optional<std::size_t> index =
                core::dimension_field_index(shape->type(), field);
            if (!index.has_value() || *index >= shape->dimensions().size()) {
                throw EditError("shape '" + names[i] + "' of " + where + " has no field '" + field +
                                "' (it has: " + field_list(shape->type()) + ")");
            }
            segments.push_back(core::Reference::Segment::make_identity(id));
            segments.push_back(core::Reference::Segment::make_name(field));
            result.kind = Kind::ShapeField;
            result.expression = shape->dimensions()[*index];
            break;
        }

        throw EditError("'" + names[i] + "' is a " + kind_label(*scope, id) + " of " + where +
                        "; only parameters and shape fields can be overridden, and only shapes "
                        "hidden");
    }

    if (segments.empty()) {
        throw EditError("'" + as_typed + "' names a submodel; name a parameter or a shape inside it");
    }
    result.target = core::Reference::from_segments(std::move(segments));
    result.file = where;
    return result;
}

// The submodel of this model that the first name stands for.
core::Submodel& instance_named(core::Document& document, const std::string& name) {
    const core::Uuid id = document.resolve_or_throw(name);
    core::Submodel* instance = document.submodel(id);
    if (instance == nullptr) {
        throw EditError("'" + name + "' is a " + kind_label(document, id) + ", not a submodel");
    }
    return *instance;
}

}  // namespace

Outcome Session::run(const OverrideCommand& command) {
    return edit([&]() -> std::string {
        const std::vector<std::string> names = split_dots(command.target);
        const Resolved resolved = resolve_path(
            *document_, children_.get(), names, command.target,
            "; to change a value of this model use 'set " + command.target + " = ...'");
        if (resolved.kind == Kind::Shape) {
            throw EditError("'" + command.target +
                            "' is a shape; set! overrides a parameter or a field of a shape (for "
                            "example " + command.target + ".width), and 'hide' hides a shape");
        }
        if (!core::is_pure_expression(resolved.expression)) {
            throw EditError("'" + resolved.label + "' is not a plain number in " + resolved.file +
                            ", so it cannot be overridden (only plain numbers can be)");
        }
        const std::string expression = stored(*document_, children_.get(), command.expression);
        core::Submodel* instance = document_->submodel(resolved.instance);
        const bool replaced = instance->find_override(resolved.target) != nullptr;
        instance->set_override(resolved.target, resolved.label, expression);
        return (replaced ? "Replaced the override of " : "Overrode ") + command.target;
    });
}

Outcome Session::run(const UnsetCommand& command) {
    return edit([&]() -> std::string {
        const std::vector<std::string> names = split_dots(command.target);
        core::Submodel& instance = instance_named(*document_, names.front());
        const std::string label = join_from(names, 1);

        std::optional<Resolved> resolved;
        std::string problem;
        try {
            resolved = resolve_path(*document_, children_.get(), names, command.target, "");
        } catch (const std::exception& error) {
            problem = error.what();
        }
        if (resolved.has_value() && resolved->kind == Kind::Shape) {
            throw EditError("'" + command.target +
                            "' is a shape; use 'show' to bring back a hidden shape");
        }

        bool removed = resolved.has_value() && instance.remove_override(resolved->target);
        if (!removed) {
            // An entry that went stale may name something that is gone: find it by its label.
            const auto& list = instance.overrides();
            const auto it = std::find_if(list.begin(), list.end(),
                                         [&label](const core::SubmodelOverride& item) {
                                             return item.name == label;
                                         });
            if (it != list.end()) {
                const core::Reference target = it->target;
                removed = instance.remove_override(target);
            }
        }
        if (!removed) {
            throw EditError(problem.empty() ? "there is no override of '" + command.target + "'"
                                            : problem);
        }
        return "Removed the override of " + command.target;
    });
}

Outcome Session::run(const HideCommand& command) {
    return edit([&]() -> std::string {
        const std::vector<std::string> names = split_dots(command.target);
        const Resolved resolved = resolve_path(*document_, children_.get(), names, command.target,
                                               "");
        if (resolved.kind != Kind::Shape) {
            throw EditError("'" + command.target + "' is not a shape; only shapes can be hidden");
        }
        core::Submodel* instance = document_->submodel(resolved.instance);
        if (!instance->hide(resolved.target, resolved.label)) {
            throw EditError("'" + command.target + "' is already hidden");
        }
        return "Hid " + command.target;
    });
}

Outcome Session::run(const ShowCommand& command) {
    return edit([&]() -> std::string {
        const std::vector<std::string> names = split_dots(command.target);
        core::Submodel& instance = instance_named(*document_, names.front());
        const std::string label = join_from(names, 1);

        std::optional<Resolved> resolved;
        std::string problem;
        try {
            resolved = resolve_path(*document_, children_.get(), names, command.target, "");
        } catch (const std::exception& error) {
            problem = error.what();
        }
        if (resolved.has_value() && resolved->kind != Kind::Shape) {
            throw EditError("'" + command.target + "' is not a shape; only shapes can be shown");
        }

        bool shown = resolved.has_value() && instance.show(resolved->target);
        if (!shown) {
            const auto& list = instance.hides();
            const auto it = std::find_if(list.begin(), list.end(),
                                         [&label](const core::SubmodelHide& item) {
                                             return item.name == label;
                                         });
            if (it != list.end()) {
                const core::Reference target = it->target;
                shown = instance.show(target);
            }
        }
        if (!shown) {
            throw EditError(problem.empty() ? "'" + command.target + "' is not hidden" : problem);
        }
        return "Showed " + command.target;
    });
}

}  // namespace ultrasimple::cmd
