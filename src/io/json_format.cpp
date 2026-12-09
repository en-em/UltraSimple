#include "io/json_format.hpp"

#include <cerrno>
#include <cmath>
#include <cstdlib>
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

// Attribute numbers are kept as text in memory. Integers stay integers so
// that "5" is written back as 5, not 5.0.
json number_from_text(const std::string& text) {
    char* end = nullptr;
    errno = 0;
    const long long integer = std::strtoll(text.c_str(), &end, 10);
    if (end != text.c_str() && *end == '\0' && errno == 0) {
        return json(integer);
    }
    end = nullptr;
    errno = 0;
    const double real = std::strtod(text.c_str(), &end);
    if (end != text.c_str() && *end == '\0' && errno == 0 && std::isfinite(real)) {
        return json(real);
    }
    return json(text);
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
        const std::string attributes_path = join(path, "attributes");
        if (!attributes->is_object()) {
            fail(attributes_path, "expected an object");
        }
        for (const auto& item : attributes->items()) {
            const std::string item_path = join(attributes_path, item.key());
            if (item.value().is_string()) {
                data.attributes[item.key()] = {false, item.value().get<std::string>()};
            } else if (item.value().is_number()) {
                data.attributes[item.key()] = {true, item.value().dump()};
            } else {
                fail(item_path, "attribute values must be strings or numbers");
            }
        }
    }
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
        json attributes = json::object();
        for (const auto& [key, value] : entry.attributes) {
            attributes[key] = value.first ? number_from_text(value.second) : json(value.second);
        }
        item["attributes"] = std::move(attributes);
        shapes.push_back(std::move(item));
    }
    root["shapes"] = std::move(shapes);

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
    if (const json* array = optional_array(root, "tombstones")) {
        for (std::size_t i = 0; i < array->size(); ++i) {
            data.tombstones.push_back(read_tombstone((*array)[i], at("tombstones", i)));
        }
    }
    return data;
}

}  // namespace ultrasimple::io
