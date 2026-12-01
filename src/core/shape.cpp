#include "core/shape.hpp"

namespace ultrasimple::core {

std::size_t expected_dimension_count(PrimitiveType type) noexcept {
    switch (type) {
        case PrimitiveType::Cuboid: return 3;
        case PrimitiveType::Pyramid: return 3;
        case PrimitiveType::TruncatedPyramid: return 5;
        case PrimitiveType::Cone: return 2;
        case PrimitiveType::TruncatedCone: return 3;
        case PrimitiveType::Sphere: return 1;
    }
    return 0;
}

std::size_t Shape::dimension_count() const noexcept {
    return expected_dimension_count(type_);
}

}  // namespace ultrasimple::core
