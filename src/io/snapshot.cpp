#include "io/snapshot.hpp"

#include <algorithm>
#include <utility>

#include "core/expression_text.hpp"
#include "core/reference.hpp"

namespace ultrasimple::io {
namespace {

core::Uuid parse_id(const std::string& path, const std::string& text) {
    core::Uuid id;
    if (!core::Uuid::parse(text, id)) {
        throw FormatError(path, "'" + text + "' is not a valid UUID");
    }
    return id;
}

// Reads the target of an override or a hide. An override targets a parameter
// (identities only) or a dimension (identities and a field name); a hide
// targets a shape (identities only).
core::Reference parse_target(const std::string& path, const std::string& text, bool is_hide) {
    const core::ReferenceParse parsed = core::Reference::parse(text);
    if (!parsed.reference.has_value()) {
        throw FormatError(path, "'" + text + "' is not a valid target: " + parsed.error);
    }
    const core::Reference& target = *parsed.reference;
    const bool valid = is_hide ? core::is_entity_path(target)
                               : (core::is_entity_path(target) || core::is_field_path(target));
    if (!valid) {
        throw FormatError(path, "'" + text +
                                    "' is not a valid target: expected the ids of submodels, "
                                    "then " +
                                    (is_hide ? std::string("the id of a shape")
                                             : std::string("the id of a parameter, or the id "
                                                           "of a shape and a field name")));
    }
    return target;
}

std::string index_path(const char* section, std::size_t index, const char* field) {
    return std::string(section) + "[" + std::to_string(index) + "]." + field;
}

// The path of a field of an entry in a list of a submodel, for example
// "submodels[0].overrides[1].target".
std::string nested_path(std::size_t submodel, const char* list, std::size_t index,
                        const char* field) {
    return "submodels[" + std::to_string(submodel) + "]." + list + "[" + std::to_string(index) +
           "]." + field;
}

std::string label(const char* section, std::size_t index, const std::string& name) {
    return std::string(section) + "[" + std::to_string(index) + "] '" + name + "'";
}

std::string identity_form(const core::Document& document, const std::string& text) {
    return core::to_identity_form(document, text).text;
}

std::vector<std::string> identity_form(const core::Document& document,
                                       const std::vector<std::string>& texts) {
    std::vector<std::string> result;
    result.reserve(texts.size());
    for (const std::string& text : texts) {
        result.push_back(identity_form(document, text));
    }
    return result;
}

}  // namespace

FileData snapshot(const core::Document& document) {
    FileData data;
    data.attributes = document.attributes();

    for (const core::Uuid& id : document.coordinate_system_ids()) {
        const core::CoordinateSystem* system = document.coordinate_system(id);
        CoordinateSystemData entry;
        entry.id = id.str();
        entry.name = system->name();
        if (system->parent().has_value()) {
            entry.parent = system->parent()->str();
        }
        entry.shift = identity_form(document, system->shift());
        entry.rotate = identity_form(document, system->rotate());
        data.coordinate_systems.push_back(std::move(entry));
    }

    for (const core::Uuid& id : document.parameter_ids()) {
        const core::Parameter* parameter = document.parameter(id);
        data.parameters.push_back(
            {id.str(), parameter->name(), identity_form(document, parameter->source())});
    }

    for (const core::Uuid& id : document.shape_ids()) {
        const core::Shape* shape = document.shape(id);
        ShapeData entry;
        entry.id = id.str();
        entry.name = shape->name();
        entry.type = primitive_name(shape->type());
        entry.coordinate_system = shape->coordinate_system().str();
        entry.dimensions = identity_form(document, shape->dimensions());
        entry.position = identity_form(document, shape->position());
        entry.color = shape->color();
        entry.opacity = shape->opacity();
        entry.attributes = shape->attributes();
        data.shapes.push_back(std::move(entry));
    }

    for (const core::Uuid& id : document.submodel_ids()) {
        const core::Submodel* instance = document.submodel(id);
        SubmodelData entry(id.str(), instance->name(), instance->path(),
                           instance->coordinate_system().str());
        for (const core::SubmodelOverride& change : instance->overrides()) {
            entry.overrides.push_back({change.target.to_string(), change.name,
                                       identity_form(document, change.expression)});
        }
        for (const core::SubmodelHide& hide : instance->hides()) {
            entry.hidden.push_back({hide.target.to_string(), hide.name});
        }
        data.submodels.push_back(std::move(entry));
    }

    // The label of a pinned parameter is its current name, so a rename shows in
    // the file; an entry whose parameter is gone keeps the label it had.
    for (const core::Control& control : document.controls()) {
        ControlData entry;
        entry.id = control.parameter.str();
        const core::Parameter* parameter = document.parameter(control.parameter);
        entry.name = parameter != nullptr ? parameter->name() : control.name;
        entry.widget = widget_name(control.widget);
        entry.min = control.min;
        entry.max = control.max;
        entry.step = control.step;
        data.controls.push_back(std::move(entry));
    }

    for (const core::Tombstone& stone : document.tombstones()) {
        data.tombstones.push_back({stone.id.str(), stone.name, kind_name(stone.kind)});
    }
    return data;
}

LoadResult build_document(const FileData& data) {
    if (data.format_version < 1 || data.format_version > kFormatVersion) {
        throw FormatError("format_version",
                          "version " + std::to_string(data.format_version) +
                              " is not supported (this editor reads up to version " +
                              std::to_string(kFormatVersion) + ")");
    }

    LoadResult result{core::Document::empty(), {}};
    core::Document& document = result.document;
    const auto warn = [&result](const std::string& where, const std::string& message) {
        result.warnings.push_back(where + ": " + message);
    };

    for (const auto& [key, value] : data.attributes) {
        document.set_attribute(key, value);
    }
    for (const std::string& key : data.numeric_attributes) {
        warn("model", "attribute '" + key + "' was a number; it is now text");
    }

    // Coordinate systems may be listed in any order, so retry until a pass
    // makes no progress. What remains has a missing parent or sits in a cycle.
    struct Pending {
        std::size_t index;
        core::Uuid id;
        std::optional<core::Uuid> parent;
    };
    std::vector<Pending> pending;
    for (std::size_t i = 0; i < data.coordinate_systems.size(); ++i) {
        const auto& entry = data.coordinate_systems[i];
        Pending item{i, parse_id(index_path("coordinate_systems", i, "id"), entry.id), {}};
        if (entry.parent.has_value()) {
            item.parent = parse_id(index_path("coordinate_systems", i, "parent"), *entry.parent);
        }
        pending.push_back(std::move(item));
    }
    for (bool progress = true; progress && !pending.empty();) {
        progress = false;
        for (auto it = pending.begin(); it != pending.end();) {
            if (it->parent.has_value() && document.coordinate_system(*it->parent) == nullptr) {
                ++it;
                continue;
            }
            const auto& entry = data.coordinate_systems[it->index];
            try {
                document.restore_coordinate_system(it->id, entry.name, it->parent);
                core::CoordinateSystem* system = document.coordinate_system(it->id);
                system->set_shift(entry.shift);
                system->set_rotate(entry.rotate);
                if (entry.shift.size() != 3) {
                    warn(label("coordinate_systems", it->index, entry.name),
                         "shift must have 3 components");
                }
                if (entry.rotate.size() != 3) {
                    warn(label("coordinate_systems", it->index, entry.name),
                         "rotate must have 3 components");
                }
            } catch (const core::DocumentError& error) {
                warn(label("coordinate_systems", it->index, entry.name),
                     std::string("skipped: ") + error.what());
            }
            it = pending.erase(it);
            progress = true;
        }
    }
    for (const Pending& item : pending) {
        warn(label("coordinate_systems", item.index, data.coordinate_systems[item.index].name),
             "skipped: parent coordinate system not found or part of a cycle");
    }

    for (std::size_t i = 0; i < data.parameters.size(); ++i) {
        const auto& entry = data.parameters[i];
        const core::Uuid id = parse_id(index_path("parameters", i, "id"), entry.id);
        try {
            document.restore_parameter(id, entry.name, entry.expr);
        } catch (const core::DocumentError& error) {
            warn(label("parameters", i, entry.name), std::string("skipped: ") + error.what());
        }
    }

    for (std::size_t i = 0; i < data.shapes.size(); ++i) {
        const auto& entry = data.shapes[i];
        const core::Uuid id = parse_id(index_path("shapes", i, "id"), entry.id);
        const core::Uuid system =
            parse_id(index_path("shapes", i, "coordinate_system"), entry.coordinate_system);
        const auto type = primitive_from_name(entry.type);
        if (!type.has_value()) {
            throw FormatError(index_path("shapes", i, "type"),
                              "unknown shape type '" + entry.type + "'");
        }
        try {
            document.restore_shape(id, entry.name, *type, system);
        } catch (const core::DocumentError& error) {
            warn(label("shapes", i, entry.name), std::string("skipped: ") + error.what());
            continue;
        }

        core::Shape* shape = document.shape(id);
        shape->set_dimensions(entry.dimensions);
        shape->set_position(entry.position);
        shape->set_color(entry.color);
        shape->set_opacity(entry.opacity);
        for (const auto& [key, value] : entry.attributes) {
            shape->set_attribute(key, value);
        }
        for (const std::string& key : entry.numeric_attributes) {
            warn(label("shapes", i, entry.name),
                 "attribute '" + key + "' was a number; it is now text");
        }
        if (entry.dimensions.size() != core::expected_dimension_count(*type)) {
            warn(label("shapes", i, entry.name),
                 "has " + std::to_string(entry.dimensions.size()) + " dimensions, expected " +
                     std::to_string(core::expected_dimension_count(*type)));
        }
        if (entry.position.size() != 3) {
            warn(label("shapes", i, entry.name), "position must have 3 components");
        }
    }

    for (std::size_t i = 0; i < data.submodels.size(); ++i) {
        const auto& entry = data.submodels[i];
        const core::Uuid id = parse_id(index_path("submodels", i, "id"), entry.id);
        const core::Uuid system =
            parse_id(index_path("submodels", i, "coordinate_system"), entry.coordinate_system);

        // A malformed target is a structural error, whether or not the entry is kept.
        std::vector<core::SubmodelOverride> changes;
        for (std::size_t j = 0; j < entry.overrides.size(); ++j) {
            const OverrideData& change = entry.overrides[j];
            changes.push_back(
                {parse_target(nested_path(i, "overrides", j, "target"), change.target, false),
                 change.name, change.expr});
        }
        std::vector<core::SubmodelHide> hides;
        for (std::size_t j = 0; j < entry.hidden.size(); ++j) {
            const HideData& hide = entry.hidden[j];
            hides.push_back(
                {parse_target(nested_path(i, "hidden", j, "target"), hide.target, true),
                 hide.name});
        }

        try {
            document.restore_submodel(id, entry.name, entry.path, system);
        } catch (const core::DocumentError& error) {
            warn(label("submodels", i, entry.name), std::string("skipped: ") + error.what());
            continue;
        }

        core::Submodel* instance = document.submodel(id);
        for (const core::SubmodelOverride& change : changes) {
            if (instance->find_override(change.target) != nullptr) {
                warn(label("submodels", i, entry.name),
                     "override of '" + change.name + "' skipped: the target is overridden twice");
                continue;
            }
            instance->set_override(change.target, change.name, change.expression);
        }
        for (const core::SubmodelHide& hide : hides) {
            if (!instance->hide(hide.target, hide.name)) {
                warn(label("submodels", i, entry.name),
                     "hide of '" + hide.name + "' skipped: the shape is hidden twice");
            }
        }
    }

    // Pinned parameters. A malformed entry is a structural error; an entry whose
    // parameter is missing (deleted by hand) is kept and reported, and the bar
    // does not show it.
    for (std::size_t i = 0; i < data.controls.size(); ++i) {
        const ControlData& entry = data.controls[i];
        const core::Uuid id = parse_id(index_path("controls", i, "id"), entry.id);
        const std::optional<core::ControlWidget> widget = widget_from_name(entry.widget);
        if (!widget.has_value()) {
            throw FormatError(index_path("controls", i, "widget"),
                              "unknown widget '" + entry.widget +
                                  "' (expected slider, field or both)");
        }
        if (entry.min.has_value() && entry.max.has_value() && *entry.min > *entry.max) {
            throw FormatError(index_path("controls", i, "min"), "min is above max");
        }
        if (entry.step.has_value() && !(*entry.step > 0.0)) {
            throw FormatError(index_path("controls", i, "step"), "step must be above 0");
        }
        if (document.find_control(id) != nullptr) {
            warn(label("controls", i, entry.name), "skipped: the parameter is pinned twice");
            continue;
        }
        if (document.parameter(id) == nullptr) {
            warn(label("controls", i, entry.name),
                 "the parameter no longer exists; the entry is kept but not shown");
        }
        core::Control control;
        control.parameter = id;
        control.name = entry.name;
        control.widget = *widget;
        control.min = entry.min;
        control.max = entry.max;
        control.step = entry.step;
        document.set_control(std::move(control));
    }

    for (std::size_t i = 0; i < data.tombstones.size(); ++i) {
        const auto& entry = data.tombstones[i];
        const core::Uuid id = parse_id(index_path("tombstones", i, "id"), entry.id);
        const auto kind = kind_from_name(entry.kind);
        if (!kind.has_value()) {
            throw FormatError(index_path("tombstones", i, "kind"),
                              "unknown entity kind '" + entry.kind + "'");
        }
        try {
            document.restore_tombstone(core::Tombstone{id, entry.name, *kind});
        } catch (const core::DocumentError& error) {
            warn(label("tombstones", i, entry.name), std::string("skipped: ") + error.what());
        }
    }

    for (const std::string& name : document.ambiguous_names()) {
        warn("name '" + name + "'", "is used by several entities; rename one of them");
    }
    return result;
}

}  // namespace ultrasimple::io
