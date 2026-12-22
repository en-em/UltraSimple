#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "core/shape.hpp"

namespace ultrasimple::core {

struct DimensionField {
    const char* name;
    std::size_t index;
};

// The index of the dimension that a field name stands for, as in
// "leg.foot.width", or nothing if the primitive has no such field. The layout of
// the truncated pyramid is not specified yet, so it has no fields. Used by the
// evaluator, the stale check of overrides and the storage of override targets.
[[nodiscard]] inline std::optional<std::size_t> dimension_field_index(PrimitiveType type,
                                                                      std::string_view field) {
    static constexpr DimensionField kBox[] = {{"width", 0}, {"height", 1}, {"depth", 2}};
    static constexpr DimensionField kPyramid[] = {{"width", 0}, {"depth", 1}, {"height", 2}};
    static constexpr DimensionField kCone[] = {{"radius", 0}, {"height", 1}};
    static constexpr DimensionField kTruncatedCone[] = {
        {"bottom_radius", 0}, {"top_radius", 1}, {"height", 2}};
    static constexpr DimensionField kSphere[] = {{"radius", 0}};

    const auto search = [&field](const auto& table) -> std::optional<std::size_t> {
        for (const auto& entry : table) {
            if (field == entry.name) {
                return entry.index;
            }
        }
        return std::nullopt;
    };

    switch (type) {
        case PrimitiveType::Box: return search(kBox);
        case PrimitiveType::Pyramid: return search(kPyramid);
        case PrimitiveType::Cone: return search(kCone);
        case PrimitiveType::TruncatedCone: return search(kTruncatedCone);
        case PrimitiveType::Sphere: return search(kSphere);
        case PrimitiveType::TruncatedPyramid: return std::nullopt;
    }
    return std::nullopt;
}

}  // namespace ultrasimple::core
