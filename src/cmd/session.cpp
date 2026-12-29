#include "cmd/session.hpp"

#include <algorithm>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <variant>

#include "cmd/appearance.hpp"
#include "cmd/attribute_text.hpp"
#include "cmd/command_parser.hpp"
#include "cmd/edit_support.hpp"
#include "cmd/workspace.hpp"
#include "core/dimension_fields.hpp"
#include "core/evaluator.hpp"
#include "core/expression_text.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {
namespace {

const std::vector<std::string> kZeros{"0", "0", "0"};
const std::vector<std::string> kOnes{"1", "1", "1"};

std::string format_number(double value) {
    std::ostringstream stream;
    stream << std::setprecision(12) << value;
    return stream.str();
}

// The folder of `file`, as an absolute path; empty if there is no file. The path
// is made absolute first: weakly_canonical leaves a relative path that does not
// exist yet relative on some platforms, which would lose the folder.
std::filesystem::path directory_of(const std::filesystem::path& file) {
    if (file.empty()) {
        return {};
    }
    std::error_code error;
    const std::filesystem::path made_absolute = std::filesystem::absolute(file, error);
    if (error) {
        return file.parent_path();
    }
    error.clear();
    const std::filesystem::path full = std::filesystem::weakly_canonical(made_absolute, error);
    return (error ? made_absolute : full).parent_path();
}

std::string shown(const core::Document& document, core::ChildSource* children,
                  const std::string& text) {
    return core::to_display_form(document, text, children).text;
}

std::string shown_vector(const core::Document& document, core::ChildSource* children,
                         const std::vector<std::string>& values) {
    std::vector<std::string> parts;
    for (const std::string& value : values) {
        parts.push_back(shown(document, children, value));
    }
    return "(" + joined(parts, ", ") + ")";
}

// The value that an override's target has in the file that defines it, with the
// name of that file: "leg.usm" and "0.9".
struct TargetValue {
    std::string file;
    std::string value;
};

std::optional<TargetValue> target_value(const core::Submodel& instance,
                                        const core::Reference& target,
                                        core::ChildSource* children) {
    if (children == nullptr || target.empty()) {
        return std::nullopt;
    }
    core::LoadedChild loaded = children->load(instance);
    if (!loaded.ok()) {
        return std::nullopt;
    }
    std::shared_ptr<const core::Document> scope = loaded.document;
    std::shared_ptr<core::ChildSource> source = loaded.source;
    std::string where = loaded.file_label;

    const std::vector<core::Reference::Segment>& segments = target.segments();
    const bool field = !segments.back().is_identity();
    if (field && segments.size() < 2) {
        return std::nullopt;
    }
    const std::size_t instances = field ? segments.size() - 2 : segments.size() - 1;
    for (std::size_t i = 0; i < instances; ++i) {
        const core::Submodel* inner = scope->submodel(segments[i].id);
        if (inner == nullptr || source == nullptr) {
            return std::nullopt;
        }
        loaded = source->load(*inner);
        if (!loaded.ok()) {
            return std::nullopt;
        }
        scope = loaded.document;
        source = loaded.source;
        where = loaded.file_label;
    }

    const core::Uuid& id = segments[instances].id;
    std::string text;
    if (field) {
        const core::Shape* shape = scope->shape(id);
        if (shape == nullptr) {
            return std::nullopt;
        }
        const std::optional<std::size_t> index =
            core::dimension_field_index(shape->type(), segments.back().name);
        if (!index.has_value() || *index >= shape->dimensions().size()) {
            return std::nullopt;
        }
        text = shape->dimensions()[*index];
    } else {
        const core::Parameter* parameter = scope->parameter(id);
        if (parameter == nullptr) {
            return std::nullopt;
        }
        text = parameter->source();
    }
    return TargetValue{where, shown(*scope, source.get(), text)};
}

// Every expression stored in an entity.
std::vector<std::string> expressions_of(const core::Document& document, const core::Uuid& id) {
    std::vector<std::string> result;
    if (const core::Parameter* parameter = document.parameter(id)) {
        result.push_back(parameter->source());
    } else if (const core::Shape* shape = document.shape(id)) {
        result = shape->dimensions();
        result.insert(result.end(), shape->position().begin(), shape->position().end());
    } else if (const core::CoordinateSystem* system = document.coordinate_system(id)) {
        result = system->shift();
        result.insert(result.end(), system->rotate().begin(), system->rotate().end());
    }
    return result;
}

// `root` and everything that cannot exist without it: shapes, submodels and
// child coordinate systems placed in it, and anything whose expressions refer
// to it or to something already in the set.
std::vector<core::Uuid> with_dependents(const core::Document& document, const core::Uuid& root) {
    std::vector<core::Uuid> all = document.parameter_ids();
    all.insert(all.end(), document.shape_ids().begin(), document.shape_ids().end());
    all.insert(all.end(), document.coordinate_system_ids().begin(),
               document.coordinate_system_ids().end());
    all.insert(all.end(), document.submodel_ids().begin(), document.submodel_ids().end());

    std::vector<core::Uuid> result{root};
    const auto in_result = [&result](const core::Uuid& id) {
        return std::find(result.begin(), result.end(), id) != result.end();
    };

    for (bool changed = true; changed;) {
        changed = false;
        for (const core::Uuid& id : all) {
            if (in_result(id)) {
                continue;
            }
            bool depends = false;
            if (const core::CoordinateSystem* system = document.coordinate_system(id)) {
                depends = system->parent().has_value() && in_result(*system->parent());
            } else if (const core::Shape* shape = document.shape(id)) {
                depends = in_result(shape->coordinate_system());
            } else if (const core::Submodel* instance = document.submodel(id)) {
                depends = in_result(instance->coordinate_system());
            }
            for (const std::string& text : expressions_of(document, id)) {
                for (const core::Uuid& member : result) {
                    if (text.find("@" + member.str()) != std::string::npos) {
                        depends = true;
                    }
                }
            }
            if (depends) {
                result.push_back(id);
                changed = true;
            }
        }
    }
    return result;
}

// An override whose expression uses something that is being deleted. Only the
// override goes; the submodel that holds it stays (D44).
struct DeadOverride {
    core::Uuid instance;
    core::Reference target;
    std::string text;  // the instance and the label, such as "leg.h"
};

std::vector<DeadOverride> overrides_using(const core::Document& document,
                                          const std::vector<core::Uuid>& doomed) {
    std::vector<DeadOverride> result;
    for (const core::Uuid& id : document.submodel_ids()) {
        if (std::find(doomed.begin(), doomed.end(), id) != doomed.end()) {
            continue;
        }
        const core::Submodel* instance = document.submodel(id);
        for (const core::SubmodelOverride& item : instance->overrides()) {
            for (const core::Uuid& gone : doomed) {
                if (item.expression.find("@" + gone.str()) != std::string::npos) {
                    result.push_back({id, item.target, instance->name() + "." + item.name});
                    break;
                }
            }
        }
    }
    return result;
}

// " (baz.usm, mid.usm)" when an undo or redo step put back a model other than
// `own`, the one the commands act on, so that a window knows what a step taken
// from another window changed. Empty when the step touched only `own`.
std::string files_changed_elsewhere(const Workspace& workspace,
                                    const std::vector<ModelId>& changed, ModelId own) {
    const bool elsewhere = std::any_of(changed.begin(), changed.end(),
                                       [own](ModelId id) { return id != own; });
    if (!elsewhere) {
        return {};
    }
    std::vector<std::string> names;
    for (const ModelId id : changed) {
        if (!workspace.file(id).empty()) {
            names.push_back(workspace.file(id).filename().string());
        }
    }
    return names.empty() ? std::string() : " (" + joined(names, ", ") + ")";
}

// "slider, min=0, max=10, step=0.5": how a pinned parameter is shown (#84).
std::string control_options(const core::Control& control) {
    std::vector<std::string> parts{io::widget_name(control.widget)};
    if (control.min.has_value()) {
        parts.push_back("min=" + format_number(*control.min));
    }
    if (control.max.has_value()) {
        parts.push_back("max=" + format_number(*control.max));
    }
    if (control.step.has_value()) {
        parts.push_back("step=" + format_number(*control.step));
    }
    return joined(parts, ", ");
}

const char* const kHelpText =
    "Commands:\n"
    "  param [name] = expression\n"
    "  box [name] [size=(w, h, d)] [position=(x, y, z)] [in=cs] [color=#rrggbb] [opacity=0..1]\n"
    "  cs [name] [parent=cs] [identity | shift=(x, y, z) rotate=(rx, ry, rz)]\n"
    "  sub name [path] [in=cs]        (add another model; path defaults to name.usm and is\n"
    "                                  relative to the folder of this model's file)\n"
    "  set target = expression        (target: param, or name.field)\n"
    "  set name.field = (e1, e2, e3)  (vector fields: size, position, shift, rotate)\n"
    "  set sub.target = ...           (a name inside a submodel: edits the file of the model\n"
    "                                  it leads to; names in the value are looked up there)\n"
    "  set! sub.target = expression   (override a parameter or a shape field of a submodel, at\n"
    "                                  any depth, for this model only; the value is read here)\n"
    "  unset! sub.target              (remove that override)\n"
    "  hide sub.shape | show sub.shape  (hide or show a shape of a submodel, at any depth)\n"
    "  edit [sub[.sub...]]            (the commands below act on that submodel's model; with\n"
    "                                  no name, on this model again; the view does not change)\n"
    "  attr [shape.]key = value       (free text; \"...\" keeps leading or trailing spaces)\n"
    "  unattr [shape.]key             (no shape: an attribute of the model)\n"
    "  rename old new\n"
    "  delete name [force]\n"
    "  move shape to cs\n"
    "  use cs                         (where new shapes and systems go)\n"
    "  pin name [min=n] [max=n] [step=n] [slider|field|both]\n"
    "                                 (show a parameter in the editing bar; pinning it again\n"
    "                                  replaces its options)\n"
    "  unpin name                     (take a parameter off the editing bar)\n"
    "  list | undo | redo | save | quit | help\n"
    "Fields: box: width height depth size position color opacity; cs: shift rotate.\n"
    "Expressions can read from a submodel: leg.height, or leg.foot.width.";

}  // namespace

Session Session::open(const std::filesystem::path& file, NamePrefixes prefixes) {
    try {
        const std::string text = io::read_text_file(file);
        io::LoadResult loaded = io::build_document(io::parse_json_text(text));
        Session session(std::move(loaded.document), file, std::move(prefixes),
                        std::move(loaded.warnings));
        for (const UnresolvedSubmodel& item : session.unresolved_submodels()) {
            session.load_warnings_.push_back("submodel '" + item.name + "': " + item.path + ": " +
                                             item.reason);
            // Overrides and hides of a submodel that cannot be used are kept.
            const core::Submodel* instance = session.document_->submodel(item.id);
            if (instance != nullptr &&
                (!instance->overrides().empty() || !instance->hides().empty())) {
                session.load_warnings_.push_back(
                    "submodel '" + item.name + "': " +
                    std::to_string(instance->overrides().size()) + " override(s) and " +
                    std::to_string(instance->hides().size()) +
                    " hide(s) are kept and apply again when the file can be used");
            }
        }
        if (!session.base_directory_.empty()) {
            for (const StaleEntry& entry :
                 find_stale(*session.document_, session.base_directory_ / file.filename())) {
                session.load_warnings_.push_back(
                    "submodel '" + entry.submodel_name + "': " +
                    (entry.is_hide ? "hide '" : "override '") + entry.label +
                    "' is stale: " + entry.reason + " (kept, not applied)");
            }
        }
        return session;
    } catch (const std::exception& error) {
        throw SessionError(file.string() + ": " + error.what());
    }
}

Session::Session(core::Document document, std::filesystem::path file, NamePrefixes prefixes,
                 std::vector<std::string> load_warnings)
    : workspace_(std::make_shared<Workspace>()),
      model_(workspace_->adopt(std::move(document), file)),
      document_(workspace_->shared_document(model_)),
      file_(std::move(file)),
      base_directory_(directory_of(file_)),
      children_(workspace_->child_source(model_)),
      prefixes_(std::move(prefixes)),
      load_warnings_(std::move(load_warnings)) {
    current_ = root_coordinate_system();
    viewer_ = ViewerLease(workspace_, viewed_model_);
}

// True if any open model differs from what was loaded or saved: a command can
// change a model other than the current one.
bool Session::dirty() const { return !workspace_->dirty_models().empty(); }

Outcome Session::execute(const Command& command) {
    return std::visit([this](const auto& typed) { return run(typed); }, command);
}

Outcome Session::execute_line(std::string_view line) {
    const ParseOutcome parsed = parse_line(line);
    if (!parsed.ok()) {
        return Outcome::failure(parsed.error);
    }
    if (!parsed.command.has_value()) {
        return Outcome::success();
    }
    return execute(*parsed.command);
}

core::Uuid Session::root_coordinate_system() const {
    for (const core::Uuid& id : document_->coordinate_system_ids()) {
        const core::CoordinateSystem* system = document_->coordinate_system(id);
        if (system != nullptr && !system->parent().has_value()) {
            return id;
        }
    }
    return core::Uuid();
}

core::Uuid Session::require_current() const {
    if (current_.is_nil() || document_->coordinate_system(current_) == nullptr) {
        throw EditError("the model has no coordinate system to place this in");
    }
    return current_;
}

core::Uuid Session::find_coordinate_system(const std::string& name) const {
    const core::Uuid id = document_->resolve_or_throw(name);
    if (document_->coordinate_system(id) == nullptr) {
        throw EditError("'" + name + "' is not a coordinate system");
    }
    return id;
}

std::string Session::new_name(const std::optional<std::string>& given, NameKind kind) const {
    if (given.has_value()) {
        if (document_->name_is_taken(*given)) {
            throw EditError("the name '" + *given + "' is already used");
        }
        return *given;
    }
    return generate_name(prefixes_, kind, [this](std::string_view name) {
        return document_->name_is_taken(name);
    });
}

void Session::fix_current() {
    if (current_.is_nil() || document_->coordinate_system(current_) == nullptr) {
        current_ = root_coordinate_system();
    }
}

void Session::restore(const io::FileData& data) {
    workspace_->replace(model_, data);
    fix_current();
}

Outcome Session::edit(const std::function<std::string()>& apply) {
    io::FileData before = io::snapshot(*document_);
    const core::Uuid current_before = current_;
    try {
        std::string message = apply();
        reject_new_references_to_unresolved(before);
        core::ModelEvaluator evaluator(*document_, children_.get());
        const core::EvaluationReport report = evaluator.evaluate();
        if (!report.ok()) {
            throw EditError("the model would no longer evaluate: " +
                            report.problems.front().message);
        }
        Workspace::HistoryEntry step;
        step.push_back({model_, std::move(before)});
        workspace_->record(std::move(step));
        workspace_->touch(model_);
        return Outcome::success(std::move(message));
    } catch (const std::exception& error) {
        restore(before);
        current_ = current_before;
        return Outcome::failure(error.what());
    }
}

Outcome Session::run(const ParamCommand& command) {
    return edit([&]() {
        const std::string expression = stored(*document_, children_.get(), command.expression);
        const std::string name = new_name(command.name, NameKind::Parameter);
        document_->add_parameter(name, expression);
        return "Created parameter " + name;
    });
}

Outcome Session::run(const BoxCommand& command) {
    return edit([&]() {
        const core::Uuid system =
            command.in.has_value() ? find_coordinate_system(*command.in) : require_current();
        const std::vector<std::string> size =
            command.size.has_value() ? stored(*document_, children_.get(), *command.size) : kOnes;
        const std::vector<std::string> position =
            command.position.has_value() ? stored(*document_, children_.get(), *command.position)
                                         : kZeros;
        const std::string name = new_name(command.name, NameKind::Box);

        const core::Uuid id = document_->add_shape(name, core::PrimitiveType::Box, system);
        core::Shape* shape = document_->shape(id);
        shape->set_dimensions(size);
        shape->set_position(position);
        if (command.color.has_value()) {
            shape->set_color(*command.color);
        }
        if (command.opacity.has_value()) {
            shape->set_opacity(*command.opacity);
        }
        return "Created box " + name;
    });
}

Outcome Session::run(const CoordinateSystemCommand& command) {
    return edit([&]() {
        const core::Uuid parent = command.parent.has_value()
                                      ? find_coordinate_system(*command.parent)
                                      : require_current();
        const bool plain = command.identity;
        const std::vector<std::string> shift =
            (!plain && command.shift.has_value()) ? stored(*document_, children_.get(), *command.shift)
                                                  : kZeros;
        const std::vector<std::string> rotate =
            (!plain && command.rotate.has_value())
                ? stored(*document_, children_.get(), *command.rotate)
                : kZeros;
        const std::string name = new_name(command.name, NameKind::CoordinateSystem);

        const core::Uuid id = document_->add_coordinate_system(name, parent);
        core::CoordinateSystem* system = document_->coordinate_system(id);
        system->set_shift(shift);
        system->set_rotate(rotate);
        return "Created coordinate system " + name;
    });
}

Outcome Session::run(const RenameCommand& command) {
    return edit([&]() {
        const core::Uuid id = document_->resolve_or_throw(command.from);
        if (document_->name_is_taken(command.to)) {
            throw EditError("the name '" + command.to + "' is already used");
        }
        document_->rename_entity(id, command.to);
        return "Renamed " + command.from + " to " + command.to;
    });
}

Outcome Session::run(const DeleteCommand& command) {
    std::vector<core::Uuid> doomed;
    try {
        const core::Uuid id = document_->resolve_or_throw(command.name);
        const core::CoordinateSystem* system = document_->coordinate_system(id);
        if (system != nullptr && !system->parent().has_value()) {
            throw EditError("'" + command.name +
                            "' is the root coordinate system and cannot be deleted");
        }
        doomed = with_dependents(*document_, id);
    } catch (const std::exception& error) {
        return Outcome::failure(error.what());
    }

    std::vector<std::string> names;
    for (const core::Uuid& id : doomed) {
        names.push_back(document_->entity(id)->name());
    }
    const std::vector<DeadOverride> dead = overrides_using(*document_, doomed);
    std::vector<std::string> dead_texts;
    for (const DeadOverride& item : dead) {
        dead_texts.push_back(item.text);
    }

    // Pins go with their parameters (#84). Only the pins of the dependents are
    // listed in the question: the pin of the parameter named is plain to see.
    std::vector<std::string> pins;
    std::vector<std::string> dependent_pins;
    for (std::size_t i = 0; i < doomed.size(); ++i) {
        if (document_->find_control(doomed[i]) != nullptr) {
            pins.push_back(names[i]);
            if (i > 0) {
                dependent_pins.push_back(names[i]);
            }
        }
    }

    if ((doomed.size() > 1 || !dead.empty()) && !command.force) {
        std::vector<std::string> also(names.begin() + 1, names.end());
        for (const std::string& text : dead_texts) {
            also.push_back("the override " + text);
        }
        for (const std::string& pinned : dependent_pins) {
            also.push_back("the pin of " + pinned);
        }
        Outcome outcome = Outcome::failure("Deleting '" + command.name +
                                           "' would also delete: " + joined(also, ", ") +
                                           ". Use 'delete " + command.name +
                                           " force' to go ahead.");
        outcome.confirmation_needed = true;
        return outcome;
    }

    return edit([&]() {
        for (const core::Uuid& id : doomed) {
            document_->remove_entity(id);
        }
        for (const DeadOverride& item : dead) {
            if (core::Submodel* instance = document_->submodel(item.instance)) {
                instance->remove_override(item.target);
            }
        }
        if (std::find(doomed.begin(), doomed.end(), current_) != doomed.end()) {
            current_ = root_coordinate_system();
        }
        std::string message = "Deleted " + joined(names, ", ");
        if (!dead_texts.empty()) {
            message += "; removed the override " + joined(dead_texts, ", ");
        }
        if (!pins.empty()) {
            message += "; removed the pin of " + joined(pins, ", ");
        }
        return message;
    });
}

Outcome Session::run(const MoveCommand& command) {
    return edit([&]() {
        const core::Uuid shape_id = document_->resolve_or_throw(command.shape);
        core::Shape* shape = document_->shape(shape_id);
        if (shape == nullptr) {
            throw EditError("'" + command.shape + "' is a " + kind_label(*document_, shape_id) +
                            ", not a shape");
        }
        shape->set_coordinate_system(find_coordinate_system(command.coordinate_system));
        return "Moved " + command.shape + " to " + command.coordinate_system;
    });
}

Outcome Session::run(const UseCommand& command) {
    try {
        current_ = find_coordinate_system(command.coordinate_system);
    } catch (const std::exception& error) {
        return Outcome::failure(error.what());
    }
    return Outcome::success("New shapes and coordinate systems now go in " +
                            command.coordinate_system);
}

Outcome Session::run(const ListCommand&) {
    core::ChildSource* children = children_.get();
    const core::Document& document = *document_;
    core::ModelEvaluator evaluator(*document_, children);
    const bool evaluated = evaluator.evaluate().ok();
    std::ostringstream out;

    out << "Coordinate systems:\n";
    for (const core::Uuid& id : document.coordinate_system_ids()) {
        const core::CoordinateSystem* system = document.coordinate_system(id);
        out << "  " << system->name();
        if (system->parent().has_value()) {
            const core::NamedEntity* parent = document.entity(*system->parent());
            out << " (in " << (parent != nullptr ? parent->name() : std::string("?")) << ")"
                << " shift=" << shown_vector(document, children, system->shift())
                << " rotate=" << shown_vector(document, children, system->rotate());
        }
        if (id == current_) {
            out << "  [current]";
        }
        out << '\n';
    }

    out << "Parameters:\n";
    for (const core::Uuid& id : document.parameter_ids()) {
        const core::Parameter* parameter = document.parameter(id);
        out << "  " << parameter->name() << " = " << shown(document, children, parameter->source());
        if (evaluated) {
            const std::optional<double> value = evaluator.parameter_value(id);
            if (value.has_value()) {
                out << "  ->  " << format_number(*value);
            }
        }
        if (const core::Control* control = document.find_control(id)) {
            out << "  [pinned: " << control_options(*control) << "]";
        }
        out << '\n';
    }
    for (const core::Control& control : document.controls()) {
        if (document.parameter(control.parameter) == nullptr) {
            out << "  [pin of missing parameter '" << control.name
                << "': " << control_options(control) << "]\n";
        }
    }

    out << "Shapes:\n";
    for (const core::Uuid& id : document.shape_ids()) {
        const core::Shape* shape = document.shape(id);
        const core::NamedEntity* system = document.entity(shape->coordinate_system());
        out << "  " << shape->name() << " (" << io::primitive_name(shape->type()) << ") in "
            << (system != nullptr ? system->name() : std::string("?"))
            << " size=" << shown_vector(document, children, shape->dimensions())
            << " position=" << shown_vector(document, children, shape->position())
            << " color=" << shape->color() << " opacity=" << format_number(shape->opacity())
            << '\n';
        for (const auto& [key, value] : shape->attributes()) {
            out << "    " << key << " = " << format_attribute_value(value) << '\n';
        }
    }

    if (document.submodel_count() > 0) {
        const std::vector<UnresolvedSubmodel> unresolved = unresolved_submodels();
        std::vector<StaleEntry> stale;
        if (!base_directory_.empty()) {
            try {
                stale = find_stale(document, base_directory_ / file_.filename(), workspace_.get());
            } catch (const std::exception&) {
                stale.clear();
            }
        }
        out << "Submodels:\n";
        for (const core::Uuid& id : document.submodel_ids()) {
            const core::Submodel* instance = document.submodel(id);
            const core::NamedEntity* system = document.entity(instance->coordinate_system());
            std::string note;
            for (const UnresolvedSubmodel& item : unresolved) {
                if (item.id == id) {
                    note = ", unresolved: " + item.reason;
                }
            }
            out << "  " << instance->name() << " (submodel" << note << ") -> "
                << instance->path() << " in "
                << (system != nullptr ? system->name() : std::string("?")) << '\n';

            for (const core::SubmodelOverride& item : instance->overrides()) {
                out << "    " << item.name << " = " << shown(document, children, item.expression);
                const std::optional<TargetValue> original =
                    target_value(*instance, item.target, children);
                if (original.has_value()) {
                    out << "  (" << original->file << ": " << original->value << ")";
                }
                for (const StaleEntry& entry : stale) {
                    if (!entry.is_hide && entry.submodel == id && entry.label == item.name) {
                        out << "  [stale: " << entry.reason << "]";
                    }
                }
                out << '\n';
            }
            if (!instance->hides().empty()) {
                std::vector<std::string> hidden;
                for (const core::SubmodelHide& hide : instance->hides()) {
                    std::string text = hide.name;
                    for (const StaleEntry& entry : stale) {
                        if (entry.is_hide && entry.submodel == id && entry.label == hide.name) {
                            text += " [stale: " + entry.reason + "]";
                        }
                    }
                    hidden.push_back(text);
                }
                out << "    hidden: " << joined(hidden, ", ") << '\n';
            }
        }
    }

    if (!document.attributes().empty()) {
        out << "Attributes:\n";
        for (const auto& [key, value] : document.attributes()) {
            out << "  " << key << " = " << format_attribute_value(value) << '\n';
        }
    }

    std::string text = out.str();
    if (!text.empty() && text.back() == '\n') {
        text.pop_back();
    }
    return Outcome::success(std::move(text));
}

Outcome Session::run(const UndoCommand&) {
    if (!workspace_->can_undo()) {
        return Outcome::failure("nothing to undo");
    }
    const std::vector<ModelId> changed = workspace_->next_undo_models();
    try {
        workspace_->undo();
    } catch (const std::exception& error) {
        return Outcome::failure(std::string("cannot undo: ") + error.what());
    }
    fix_current();
    return Outcome::success("Undone" + files_changed_elsewhere(*workspace_, changed, model_));
}

Outcome Session::run(const RedoCommand&) {
    if (!workspace_->can_redo()) {
        return Outcome::failure("nothing to redo");
    }
    const std::vector<ModelId> changed = workspace_->next_redo_models();
    try {
        workspace_->redo();
    } catch (const std::exception& error) {
        return Outcome::failure(std::string("cannot redo: ") + error.what());
    }
    fix_current();
    return Outcome::success("Redone" + files_changed_elsewhere(*workspace_, changed, model_));
}

// Writes the current model, and every other open model that has unsaved changes.
// A write that fails does not stop the others; each file is reported.
Outcome Session::run(const SaveCommand&) {
    if (file_.empty()) {
        return Outcome::failure("there is no file to save to");
    }
    std::vector<ModelId> order{model_};
    for (const ModelId id : workspace_->dirty_models()) {
        if (id != model_) {
            order.push_back(id);
        }
    }

    std::vector<std::string> saved;
    std::vector<std::string> failed;
    for (const ModelId id : order) {
        const SaveResult result = workspace_->save(id);
        const std::string shown_file = id == model_ ? file_.string() : result.file.string();
        if (result.ok()) {
            saved.push_back(shown_file);
        } else {
            failed.push_back("could not save " + shown_file + ": " + result.error);
        }
    }

    std::string message;
    if (!saved.empty()) {
        message = "Saved " + joined(saved, ", ");
    }
    if (!failed.empty()) {
        if (!message.empty()) {
            message += "; ";
        }
        return Outcome::failure(message + joined(failed, "; "));
    }
    return Outcome::success(message);
}

Outcome Session::run(const QuitCommand&) {
    Outcome outcome = Outcome::success();
    outcome.quit = true;
    return outcome;
}

Outcome Session::run(const HelpCommand&) { return Outcome::success(kHelpText); }

}  // namespace ultrasimple::cmd
