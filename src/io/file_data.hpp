#pragma once

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/control.hpp"
#include "core/entity.hpp"
#include "core/shape.hpp"

namespace ultrasimple::io {

// Version written by this editor. Files with a higher version are refused.
inline constexpr int kFormatVersion = 1;

// Thrown when a file is structurally wrong: bad JSON, a missing or mistyped
// field, a malformed UUID, an unsupported version. path() locates the problem
// inside the file, for example "shapes[2].dimensions".
class FormatError : public std::runtime_error {
public:
    FormatError(std::string path, const std::string& message)
        : std::runtime_error(path.empty() ? message : path + ": " + message),
          path_(std::move(path)) {}

    [[nodiscard]] const std::string& path() const noexcept { return path_; }

private:
    std::string path_;
};

// Plain-data mirror of a saved file. Identities are kept as text here and
// validated when a Document is built, so the JSON layer stays free of logic.
struct CoordinateSystemData {
    std::string id;
    std::string name;
    std::optional<std::string> parent;
    std::vector<std::string> shift{"0", "0", "0"};
    std::vector<std::string> rotate{"0", "0", "0"};
    bool operator==(const CoordinateSystemData&) const = default;
};

struct ParameterData {
    std::string id;
    std::string name;
    std::string expr;
    bool operator==(const ParameterData&) const = default;
};

struct ShapeData {
    std::string id;
    std::string name;
    std::string type;
    std::string coordinate_system;
    std::vector<std::string> dimensions;
    std::vector<std::string> position{"0", "0", "0"};
    std::string color{"#cccccc"};
    double opacity{1.0};
    // Attribute values are always text. Files may hold numbers (older files and
    // hand edits); the reader converts them to text and lists their names in
    // numeric_attributes so that loading can warn. Saving always writes text.
    std::map<std::string, std::string> attributes;
    std::vector<std::string> numeric_attributes;
    bool operator==(const ShapeData&) const = default;
};

// An override a container makes of a value somewhere below a submodel instance
// (PROJECT.md section 8.3). `target` is a path of identities, written
// "@<id>.@<id>...": the ids of the instances to pass through, then the id of the
// parameter, or the id of a shape and a field name such as "width". `name` is a
// label for messages; `expr` is written in the container's scope.
struct OverrideData {
    std::string target;
    std::string name;
    std::string expr;
    bool operator==(const OverrideData&) const = default;
};

// A shape below the instance that the container hides; `target` is the ids of
// the instances to pass through, then the id of the shape.
struct HideData {
    std::string target;
    std::string name;
    bool operator==(const HideData&) const = default;
};

// An instance of another model. `path` is kept as written, relative to the
// folder of the file that holds this entry.
struct SubmodelData {
    std::string id;
    std::string name;
    std::string path;
    std::string coordinate_system;
    std::vector<OverrideData> overrides;
    std::vector<HideData> hidden;

    SubmodelData() = default;
    SubmodelData(std::string id_text, std::string name_text, std::string path_text,
                 std::string coordinate_system_text)
        : id(std::move(id_text)),
          name(std::move(name_text)),
          path(std::move(path_text)),
          coordinate_system(std::move(coordinate_system_text)) {}

    bool operator==(const SubmodelData&) const = default;
};

// A parameter pinned to the editing bar (#84). `id` is the parameter's id;
// `name` is a label; `widget` is "slider", "field" or "both".
struct ControlData {
    std::string id;
    std::string name;
    std::string widget{"both"};
    std::optional<double> min;
    std::optional<double> max;
    std::optional<double> step;
    bool operator==(const ControlData&) const = default;
};

struct TombstoneData {
    std::string id;
    std::string name;
    std::string kind;
    bool operator==(const TombstoneData&) const = default;
};

struct FileData {
    int format_version{kFormatVersion};
    std::vector<CoordinateSystemData> coordinate_systems;
    std::vector<ParameterData> parameters;
    std::vector<ShapeData> shapes;
    std::vector<SubmodelData> submodels;
    // Pinned parameters; always written, a missing array counts as empty.
    std::vector<ControlData> controls;
    std::vector<TombstoneData> tombstones;
    // Attributes of the model itself, with the same rules as the shapes' ones.
    std::map<std::string, std::string> attributes;
    std::vector<std::string> numeric_attributes;
    bool operator==(const FileData&) const = default;
};

// Names used in files: "box", "truncated_cone", ... and "parameter",
// "shape", "coordinate_system", "submodel".
[[nodiscard]] std::string primitive_name(core::PrimitiveType type);
[[nodiscard]] std::optional<core::PrimitiveType> primitive_from_name(std::string_view name);
[[nodiscard]] std::string kind_name(core::EntityKind kind);
[[nodiscard]] std::optional<core::EntityKind> kind_from_name(std::string_view name);

// "slider", "field" and "both".
[[nodiscard]] inline std::string widget_name(core::ControlWidget widget) {
    switch (widget) {
        case core::ControlWidget::Slider: return "slider";
        case core::ControlWidget::Field: return "field";
        case core::ControlWidget::Both: break;
    }
    return "both";
}

[[nodiscard]] inline std::optional<core::ControlWidget> widget_from_name(std::string_view name) {
    if (name == "slider") {
        return core::ControlWidget::Slider;
    }
    if (name == "field") {
        return core::ControlWidget::Field;
    }
    if (name == "both") {
        return core::ControlWidget::Both;
    }
    return std::nullopt;
}

}  // namespace ultrasimple::io
