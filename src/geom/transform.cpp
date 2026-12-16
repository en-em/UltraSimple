#include "geom/transform.hpp"

#include <utility>
#include <vector>

namespace ultrasimple::geom {
namespace {

MatrixResult failure(std::string message) {
    return MatrixResult{std::nullopt, std::move(message)};
}

}  // namespace

MatrixResult world_matrix(const core::Document& document, const core::ModelEvaluator& evaluator,
                          const core::Uuid& system) {
    std::vector<const core::CoordinateSystem*> chain;
    std::optional<core::Uuid> current = system;
    while (current.has_value()) {
        const core::CoordinateSystem* found = document.coordinate_system(*current);
        if (found == nullptr) {
            return failure(chain.empty() ? std::string("unknown coordinate system")
                                         : "coordinate system '" + chain.back()->name() +
                                               "' has a parent that does not exist");
        }
        if (chain.size() == document.coordinate_system_count()) {
            return failure("coordinate system '" + found->name() + "' is part of a parent cycle");
        }
        chain.push_back(found);
        current = found->parent();
    }

    Mat4 result;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        const core::CoordinateSystem& step = **it;
        double shift[3];
        double rotate[3];
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const auto s = evaluator.shift_value(step.id(), axis);
            const auto r = evaluator.rotate_value(step.id(), axis);
            if (!s.has_value() || !r.has_value()) {
                return failure("coordinate system '" + step.name() +
                               "' has no evaluated shift or rotation");
            }
            shift[axis] = *s;
            rotate[axis] = *r;
        }
        result = result * local_matrix({shift[0], shift[1], shift[2]},
                                       {rotate[0], rotate[1], rotate[2]});
    }
    return MatrixResult{result, {}};
}

MatrixResult shape_matrix(const core::Document& document, const core::ModelEvaluator& evaluator,
                          const core::Uuid& shape_id) {
    const core::Shape* shape = document.shape(shape_id);
    if (shape == nullptr) {
        return failure("unknown shape");
    }

    const MatrixResult world = world_matrix(document, evaluator, shape->coordinate_system());
    if (!world.matrix.has_value()) {
        return failure("shape '" + shape->name() + "': " + world.error);
    }

    double position[3];
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const auto value = evaluator.position_value(shape_id, axis);
        if (!value.has_value()) {
            return failure("shape '" + shape->name() + "' has no evaluated position");
        }
        position[axis] = *value;
    }
    return MatrixResult{*world.matrix * Mat4::translation({position[0], position[1], position[2]}),
                        {}};
}

}  // namespace ultrasimple::geom
