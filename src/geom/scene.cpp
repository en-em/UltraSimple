#include "geom/scene.hpp"

#include <algorithm>
#include <utility>

#include "geom/transform.hpp"

namespace ultrasimple::geom {
namespace {

const char* type_name(core::PrimitiveType type) {
    switch (type) {
        case core::PrimitiveType::Box: return "box";
        case core::PrimitiveType::Pyramid: return "pyramid";
        case core::PrimitiveType::TruncatedPyramid: return "truncated pyramid";
        case core::PrimitiveType::Cone: return "cone";
        case core::PrimitiveType::TruncatedCone: return "truncated cone";
        case core::PrimitiveType::Sphere: return "sphere";
    }
    return "shape";
}

int hex_value(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

}  // namespace

std::optional<std::array<float, 3>> parse_color(std::string_view text) {
    if (text.size() != 7 || text.front() != '#') {
        return std::nullopt;
    }
    std::array<float, 3> color{};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const int high = hex_value(text[1 + channel * 2]);
        const int low = hex_value(text[2 + channel * 2]);
        if (high < 0 || low < 0) {
            return std::nullopt;
        }
        color[channel] = static_cast<float>(high * 16 + low) / 255.0f;
    }
    return color;
}

SceneResult build_scene(const core::Document& document, const core::ModelEvaluator& evaluator) {
    SceneResult result;

    for (const core::Uuid& id : document.shape_ids()) {
        const core::Shape* shape = document.shape(id);
        const std::string label = "shape '" + shape->name() + "'";

        if (shape->type() != core::PrimitiveType::Box) {
            result.warnings.push_back(label + ": " + type_name(shape->type()) +
                                      " has no mesh yet and is not drawn");
            continue;
        }

        double dimensions[3];
        bool evaluated = true;
        for (std::size_t i = 0; i < 3; ++i) {
            const auto value = evaluator.dimension_value(id, i);
            if (!value.has_value()) {
                evaluated = false;
                break;
            }
            dimensions[i] = *value;
        }
        if (!evaluated) {
            result.warnings.push_back(label + ": no evaluated dimensions, is not drawn");
            continue;
        }
        if (dimensions[0] < 0.0 || dimensions[1] < 0.0 || dimensions[2] < 0.0) {
            result.warnings.push_back(label + ": a dimension is negative, is not drawn");
            continue;
        }

        const MatrixResult placement = shape_matrix(document, evaluator, id);
        if (!placement.matrix.has_value()) {
            result.warnings.push_back(placement.error + ", is not drawn");
            continue;
        }

        SceneShape drawn;
        drawn.id = id;
        drawn.name = shape->name();
        drawn.type = shape->type();
        drawn.mesh = make_box(dimensions[0], dimensions[1], dimensions[2]);
        drawn.world = *placement.matrix;

        if (const auto color = parse_color(shape->color())) {
            drawn.color = *color;
        } else {
            result.warnings.push_back(label + ": colour '" + shape->color() +
                                      "' is not #rrggbb, using the default");
        }

        const double opacity = shape->opacity();
        drawn.opacity = std::clamp(opacity, 0.0, 1.0);
        if (opacity != drawn.opacity) {
            result.warnings.push_back(label + ": opacity is outside 0 to 1, clamped");
        }

        result.scene.shapes.push_back(std::move(drawn));
    }
    return result;
}

}  // namespace ultrasimple::geom
