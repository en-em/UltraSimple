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
                          const core::Uuid& system, const core::ModelEvaluator* root,
                          const core::InstanceChain* chain) {
    std::vector<const core::CoordinateSystem*> parents;
    std::optional<core::Uuid> current = system;
    while (current.has_value()) {
        const core::CoordinateSystem* found = document.coordinate_system(*current);
        if (found == nullptr) {
            return failure(parents.empty() ? std::string("unknown coordinate system")
                                           : "coordinate system '" + parents.back()->name() +
                                                 "' has a parent that does not exist");
        }
        if (parents.size() == document.coordinate_system_count()) {
            return failure("coordinate system '" + found->name() + "' is part of a parent cycle");
        }
        parents.push_back(found);
        current = found->parent();
    }

    const bool inside_instance = root != nullptr && chain != nullptr;

    Mat4 result;
    for (auto it = parents.rbegin(); it != parents.rend(); ++it) {
        const core::CoordinateSystem& step = **it;
        double shift[3];
        double rotate[3];
        for (std::size_t axis = 0; axis < 3; ++axis) {
            std::optional<double> s;
            std::optional<double> r;
            if (inside_instance) {
                s = root->shift_value(*chain, step.id(), axis);
                r = root->rotate_value(*chain, step.id(), axis);
            }
            if (!s.has_value()) {
                s = evaluator.shift_value(step.id(), axis);
            }
            if (!r.has_value()) {
                r = evaluator.rotate_value(step.id(), axis);
            }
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
                          const core::Uuid& shape_id, const core::ModelEvaluator* root,
                          const core::InstanceChain* chain) {
    const core::Shape* shape = document.shape(shape_id);
    if (shape == nullptr) {
        return failure("unknown shape");
    }

    const MatrixResult world =
        world_matrix(document, evaluator, shape->coordinate_system(), root, chain);
    if (!world.matrix.has_value()) {
        return failure("shape '" + shape->name() + "': " + world.error);
    }

    const bool inside_instance = root != nullptr && chain != nullptr;
    double position[3];
    for (std::size_t axis = 0; axis < 3; ++axis) {
        std::optional<double> value;
        if (inside_instance) {
            value = root->position_value(*chain, shape_id, axis);
        }
        if (!value.has_value()) {
            value = evaluator.position_value(shape_id, axis);
        }
        if (!value.has_value()) {
            return failure("shape '" + shape->name() + "' has no evaluated position");
        }
        position[axis] = *value;
    }
    return MatrixResult{*world.matrix * Mat4::translation({position[0], position[1], position[2]}),
                        {}};
}

}  // namespace ultrasimple::geom
