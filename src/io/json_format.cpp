#include "io/json_format.hpp"

#include <map>
#include <string>

#include <nlohmann/json.hpp>

namespace ultrasimple::io {
namespace {

using json = nlohmann::json;

// ---- writing ----

json strings_to_json(const std::vector<std::string>& values) {
    json array = json::array();
    for (const std::string& value : values) {
        array.push_back(value);
    }
    return array;
}

json attributes_to_json(const std::map<std::string, std::string>& attributes) {
    json object = json::object();
    for (const auto& [key, value] : attributes) {
        object[key] = value;
    }
    return object;
}

// ---- reading ----

std::string join(const std::string& path, const std::string& key) {
    return path.empty() ? key : path + "." + key;
}

std::string at(const std::string& path, std::size_t index) {
    return path + "[" + std::to_string(index) + "]";
}

[[noreturn]] void fail(const std::string& path, const std::string& message) {
    throw FormatError(path, message);
}

const json* find_member(const json& object, const std::string& path, const std::string& key) {
    if (!object.is_object()) {
        fail(path, "expected an object");
    }
    const auto it = object.find(key);
    return it == object.end() ? nullptr : &*it;
}

const json& require_member(const json& object, const std::string& path, const std::string& key) {
    const json* member = find_member(object, path, key);
    if (member == nullptr) {
        fail(join(path, key), "missing required field");
    }
    return *member;
}

std::string string_value(const json& value, const std::string& path) {
    if (!value.is_string()) {
        fail(path, "expected a string");
    }
    return value.get<std::string>();
}

std::string required_string(const json& object, const std::string& path, const std::string& key) {
    return string_value(require_member(object, path, key), join(path, key));
}

std::vector<std::string> string_array(const json& value, const std::string& path) {
    if (!value.is_array()) {
        fail(path, "expected an array of strings");
    }
    std::vector<std::string> result;
    for (std::size_t i = 0; i < value.size(); ++i) {
        result.push_back(string_value(value[i], at(path, i)));
    }
    return result;
}

// Reads an attributes object, for a shape or for the model. Numbers become
// text and their names are recorded so that loading can warn.
void read_attributes(const json& value, const std::string& path,
                     std::map<std::string, std::string>& attributes,
                     std::vector<std::string>& numeric) {
    if (!value.is_object()) {
        fail(path, "expected an object");
    }
    for (const auto& item : value.items()) {
        const std::string item_path = join(path, item.key());
        if (item.value().is_string()) {
            attributes[item.key()] = item.value().get<std::string>();
        } else if (item.value().is_number()) {
            attributes[item.key()] = item.value().dump();
            numeric.push_back(item.key());
        } else {
            fail(item_path, "attribute values must be text (numbers are converted to text)");
        }
    }
}

const json* optional_array(const json& root, const std::string& key) {
    const json* member = find_member(root, "", key);
    if (member == nullptr) {
        return nullptr;
    }
    if (!member->is_array()) {
        fail(key, "expected an array");
    }
    return member;
}

CoordinateSystemData read_coordinate_system(const json& value, const std::string& path) {
    CoordinateSystemData data;
    data.id = required_string(value, path, "id");
    data.name = required_string(value, path, "name");
    if (const json* parent = find_member(value, path, "parent"); parent != nullptr) {
        if (!parent->is_null()) {
            data.parent = string_value(*parent, join(path, "parent"));
        }
    }
    if (const json* shift = find_member(value, path, "shift"); shift != nullptr) {
        data.shift = string_array(*shift, join(path, "shift"));
    }
    if (const json* rotate = find_member(value, path, "rotate"); rotate != nullptr) {
        data.rotate = string_array(*rotate, join(path, "rotate"));
    }
    return data;
}

ParameterData read_parameter(const json& value, const std::string& path) {
    ParameterData data;
    data.id = required_string(value, path, "id");
    data.name = required_string(value, path, "name");
    data.expr = required_string(value, path, "expr");
    return data;
}

ShapeData read_shape(const json& value, const std::string& path) {
    ShapeData data;
    data.id = required_string(value, path, "id");
    data.name = required_string(value, path, "name");
    data.type = required_string(value, path, "type");
    data.coordinate_system = required_string(value, path, "coordinate_system");
    data.dimensions =
        string_array(require_member(value, path, "dimensions"), join(path, "dimensions"));

    if (const json* position = find_member(value, path, "position"); position != nullptr) {
        data.position = string_array(*position, join(path, "position"));
    }
    if (const json* color = find_member(value, path, "color"); color != nullptr) {
        data.color = string_value(*color, join(path, "color"));
    }
    if (const json* opacity = find_member(value, path, "opacity"); opacity != nullptr) {
        if (!opacity->is_number()) {
            fail(join(path, "opacity"), "expected a number");
        }
        data.opacity = opacity->get<double>();
    }
    if (const json* attributes = find_member(value, path, "attributes"); attributes != nullptr) {
        read_attributes(*attributes, join(path, "attributes"), data.attributes,
                        data.numeric_attributes);
    }
    return data;
}

SubmodelData read_submodel(const json& value, const std::string& path) {
    SubmodelData data;
    data.id = required_string(value, path, "id");
    data.name = required_string(value, path, "name");
    data.path = required_string(value, path, "path");
    data.coordinate_system = required_string(value, path, "coordinate_system");

    // The two lists may be absent; they then count as empty.
    if (const json* list = find_member(value, path, "overrides"); list != nullptr) {
        const std::string list_path = join(path, "overrides");
        if (!list->is_array()) {
            fail(list_path, "expected an array");
        }
        for (std::size_t i = 0; i < list->size(); ++i) {
            const std::string item_path = at(list_path, i);
            OverrideData entry;
            entry.target = required_string((*list)[i], item_path, "target");
            entry.name = required_string((*list)[i], item_path, "name");
            entry.expr = required_string((*list)[i], item_path, "expr");
            data.overrides.push_back(std::move(entry));
        }
    }
    if (const json* list = find_member(value, path, "hidden"); list != nullptr) {
        const std::string list_path = join(path, "hidden");
        if (!list->is_array()) {
            fail(list_path, "expected an array");
        }
        for (std::size_t i = 0; i < list->size(); ++i) {
            const std::string item_path = at(list_path, i);
            HideData entry;
            entry.target = required_string((*list)[i], item_path, "target");
            entry.name = required_string((*list)[i], item_path, "name");
            data.hidden.push_back(std::move(entry));
        }
    }
    return data;
}

// An optional number: absent gives nothing; present but not a number is an error.
std::optional<double> optional_number(const json& object, const std::string& path,
                                      const std::string& key) {
    const json* member = find_member(object, path, key);
    if (member == nullptr) {
        return std::nullopt;
    }
    if (!member->is_number()) {
        fail(join(path, key), "expected a number");
    }
    return member->get<double>();
}

// Only the id is required; the label defaults to empty and the widget to both.
ControlData read_control(const json& value, const std::string& path) {
    ControlData data;
    data.id = required_string(value, path, "id");
    if (const json* name = find_member(value, path, "name"); name != nullptr) {
        data.name = string_value(*name, join(path, "name"));
    }
    if (const json* widget = find_member(value, path, "widget"); widget != nullptr) {
        data.widget = string_value(*widget, join(path, "widget"));
    }
    data.min = optional_number(value, path, "min");
    data.max = optional_number(value, path, "max");
    data.step = optional_number(value, path, "step");
    return data;
}

TombstoneData read_tombstone(const json& value, const std::string& path) {
    TombstoneData data;
    data.id = required_string(value, path, "id");
    data.name = required_string(value, path, "name");
    data.kind = required_string(value, path, "kind");
    return data;
}

}  // namespace

std::string to_json_text(const FileData& data) {
    json root = json::object();
    root["format_version"] = data.format_version;
    root["attributes"] = attributes_to_json(data.attributes);

    json systems = json::array();
    for (const auto& entry : data.coordinate_systems) {
        json item = json::object();
        item["id"] = entry.id;
        item["name"] = entry.name;
        item["parent"] = entry.parent.has_value() ? json(*entry.parent) : json(nullptr);
        item["shift"] = strings_to_json(entry.shift);
        item["rotate"] = strings_to_json(entry.rotate);
        systems.push_back(std::move(item));
    }
    root["coordinate_systems"] = std::move(systems);

    json parameters = json::array();
    for (const auto& entry : data.parameters) {
        json item = json::object();
        item["id"] = entry.id;
        item["name"] = entry.name;
        item["expr"] = entry.expr;
        parameters.push_back(std::move(item));
    }
    root["parameters"] = std::move(parameters);

    json shapes = json::array();
    for (const auto& entry : data.shapes) {
        json item = json::object();
        item["id"] = entry.id;
        item["name"] = entry.name;
        item["type"] = entry.type;
        item["coordinate_system"] = entry.coordinate_system;
        item["dimensions"] = strings_to_json(entry.dimensions);
        item["position"] = strings_to_json(entry.position);
        item["color"] = entry.color;
        item["opacity"] = entry.opacity;
        item["attributes"] = attributes_to_json(entry.attributes);
        shapes.push_back(std::move(item));
    }
    root["shapes"] = std::move(shapes);

    json submodels = json::array();
    for (const auto& entry : data.submodels) {
        json item = json::object();
        item["id"] = entry.id;
        item["name"] = entry.name;
        item["path"] = entry.path;
        item["coordinate_system"] = entry.coordinate_system;

        json changes = json::array();
        for (const auto& change : entry.overrides) {
            json change_item = json::object();
            change_item["target"] = change.target;
            change_item["name"] = change.name;
            change_item["expr"] = change.expr;
            changes.push_back(std::move(change_item));
        }
        item["overrides"] = std::move(changes);

        json hides = json::array();
        for (const auto& hide : entry.hidden) {
            json hide_item = json::object();
            hide_item["target"] = hide.target;
            hide_item["name"] = hide.name;
            hides.push_back(std::move(hide_item));
        }
        item["hidden"] = std::move(hides);

        submodels.push_back(std::move(item));
    }
    root["submodels"] = std::move(submodels);

    // Always written, also when empty (like "submodels", D38).
    json controls = json::array();
    for (const auto& entry : data.controls) {
        json item = json::object();
        item["id"] = entry.id;
        item["name"] = entry.name;
        item["widget"] = entry.widget;
        if (entry.min.has_value()) {
            item["min"] = *entry.min;
        }
        if (entry.max.has_value()) {
            item["max"] = *entry.max;
        }
        if (entry.step.has_value()) {
            item["step"] = *entry.step;
        }
        controls.push_back(std::move(item));
    }
    root["controls"] = std::move(controls);

    json tombstones = json::array();
    for (const auto& entry : data.tombstones) {
        json item = json::object();
        item["id"] = entry.id;
        item["name"] = entry.name;
        item["kind"] = entry.kind;
        tombstones.push_back(std::move(item));
    }
    root["tombstones"] = std::move(tombstones);

    return root.dump(2) + "\n";
}

FileData parse_json_text(std::string_view text) {
    json root;
    try {
        root = json::parse(std::string(text));
    } catch (const json::parse_error& error) {
        throw FormatError("", std::string("invalid JSON: ") + error.what());
    }

    const json& version = require_member(root, "", "format_version");
    if (!version.is_number_integer()) {
        fail("format_version", "expected an integer");
    }

    FileData data;
    data.format_version = version.get<int>();
    if (data.format_version > kFormatVersion) {
        fail("format_version", "file version " + std::to_string(data.format_version) +
                                   " is newer than this editor supports (" +
                                   std::to_string(kFormatVersion) + ")");
    }

    if (const json* attributes = find_member(root, "", "attributes"); attributes != nullptr) {
        read_attributes(*attributes, "attributes", data.attributes, data.numeric_attributes);
    }
    if (const json* array = optional_array(root, "coordinate_systems")) {
        for (std::size_t i = 0; i < array->size(); ++i) {
            data.coordinate_systems.push_back(
                read_coordinate_system((*array)[i], at("coordinate_systems", i)));
        }
    }
    if (const json* array = optional_array(root, "parameters")) {
        for (std::size_t i = 0; i < array->size(); ++i) {
            data.parameters.push_back(read_parameter((*array)[i], at("parameters", i)));
        }
    }
    if (const json* array = optional_array(root, "shapes")) {
        for (std::size_t i = 0; i < array->size(); ++i) {
            data.shapes.push_back(read_shape((*array)[i], at("shapes", i)));
        }
    }
    if (const json* array = optional_array(root, "submodels")) {
        for (std::size_t i = 0; i < array->size(); ++i) {
            data.submodels.push_back(read_submodel((*array)[i], at("submodels", i)));
        }
    }
    if (const json* array = optional_array(root, "controls")) {
        for (std::size_t i = 0; i < array->size(); ++i) {
            data.controls.push_back(read_control((*array)[i], at("controls", i)));
        }
    }
    if (const json* array = optional_array(root, "tombstones")) {
        for (std::size_t i = 0; i < array->size(); ++i) {
            data.tombstones.push_back(read_tombstone((*array)[i], at("tombstones", i)));
        }
    }
    return data;
}

}  // namespace ultrasimple::io
