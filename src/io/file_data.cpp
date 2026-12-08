#include "io/file_data.hpp"

namespace ultrasimple::io {
namespace {

struct PrimitiveName {
    core::PrimitiveType type;
    const char* name;
};

constexpr PrimitiveName kPrimitives[] = {
    {core::PrimitiveType::Cuboid, "cuboid"},
    {core::PrimitiveType::Pyramid, "pyramid"},
    {core::PrimitiveType::TruncatedPyramid, "truncated_pyramid"},
    {core::PrimitiveType::Cone, "cone"},
    {core::PrimitiveType::TruncatedCone, "truncated_cone"},
    {core::PrimitiveType::Sphere, "sphere"},
};

struct KindName {
    core::EntityKind kind;
    const char* name;
};

constexpr KindName kKinds[] = {
    {core::EntityKind::Parameter, "parameter"},
    {core::EntityKind::Shape, "shape"},
    {core::EntityKind::CoordinateSystem, "coordinate_system"},
    {core::EntityKind::Submodel, "submodel"},
};

}  // namespace

std::string primitive_name(core::PrimitiveType type) {
    for (const auto& entry : kPrimitives) {
        if (entry.type == type) {
            return entry.name;
        }
    }
    return "unknown";
}

std::optional<core::PrimitiveType> primitive_from_name(std::string_view name) {
    for (const auto& entry : kPrimitives) {
        if (name == entry.name) {
            return entry.type;
        }
    }
    return std::nullopt;
}

std::string kind_name(core::EntityKind kind) {
    for (const auto& entry : kKinds) {
        if (entry.kind == kind) {
            return entry.name;
        }
    }
    return "unknown";
}

std::optional<core::EntityKind> kind_from_name(std::string_view name) {
    for (const auto& entry : kKinds) {
        if (name == entry.name) {
            return entry.kind;
        }
    }
    return std::nullopt;
}

}  // namespace ultrasimple::io
