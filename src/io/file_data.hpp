#pragma once

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

// An instance of another model. `path` is kept as written, relative to the
// folder of the file that holds this entry.
struct SubmodelData {
    std::string id;
    std::string name;
    std::string path;
    std::string coordinate_system;
    bool operator==(const SubmodelData&) const = default;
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

}  // namespace ultrasimple::io
