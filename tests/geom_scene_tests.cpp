#include <cmath>
#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "geom/scene.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
using ultrasimple::geom::build_scene;
using ultrasimple::geom::parse_color;
using ultrasimple::geom::SceneResult;
using ultrasimple::geom::SceneShape;

namespace {

Uuid add_box(Document& document, const std::string& name, const Uuid& system,
             std::vector<std::string> dimensions, std::vector<std::string> position = {"0", "0", "0"}) {
    const Uuid id = document.add_shape(name, PrimitiveType::Box, system);
    document.shape(id)->set_dimensions(std::move(dimensions));
    document.shape(id)->set_position(std::move(position));
    return id;
}

struct Extent {
    float min[3] = {1e30f, 1e30f, 1e30f};
    float max[3] = {-1e30f, -1e30f, -1e30f};
};

Extent extent_of(const SceneShape& shape) {
    Extent extent;
    for (const auto& vertex : shape.mesh.vertices) {
        for (int axis = 0; axis < 3; ++axis) {
            extent.min[axis] = std::fmin(extent.min[axis], vertex.position[axis]);
            extent.max[axis] = std::fmax(extent.max[axis], vertex.position[axis]);
        }
    }
    return extent;
}

bool warns_about(const SceneResult& result, const std::string& text) {
    for (const auto& warning : result.warnings) {
        if (warning.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(a_parameter_driven_box_becomes_one_scene_shape) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    document.add_parameter("w", "2");
    add_box(document, "B", origin, {"w", "3", "4"}, {"1", "0", "0"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    const SceneResult result = build_scene(document, evaluator);
    CHECK(result.warnings.empty());
    CHECK(result.scene.shapes.size() == 1);
    const SceneShape& shape = result.scene.shapes.front();
    CHECK(shape.name == "B");

    const Extent extent = extent_of(shape);
    CHECK_NEAR(extent.max[0], 2.0, 1e-6);  // width
    CHECK_NEAR(extent.max[1], 4.0, 1e-6);  // depth
    CHECK_NEAR(extent.max[2], 3.0, 1e-6);  // height

    const auto corner = shape.world.transform_point({0, 0, 0});
    CHECK_NEAR(corner.x, 1.0, 1e-9);
    CHECK_NEAR(corner.y, 0.0, 1e-9);
    CHECK_NEAR(corner.z, 0.0, 1e-9);
}

TEST(a_box_in_a_shifted_and_rotated_system_is_placed_correctly) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid c = document.add_coordinate_system("c", origin);
    document.coordinate_system(c)->set_shift({"10", "0", "0"});
    document.coordinate_system(c)->set_rotate({"0", "0", "90"});
    add_box(document, "B", c, {"1", "1", "1"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    const SceneResult result = build_scene(document, evaluator);
    CHECK(result.scene.shapes.size() == 1);
    // The box's x axis points along the world's y axis in this system.
    const auto point = result.scene.shapes.front().world.transform_point({1, 0, 0});
    CHECK_NEAR(point.x, 10.0, 1e-9);
    CHECK_NEAR(point.y, 1.0, 1e-9);
    CHECK_NEAR(point.z, 0.0, 1e-9);
}

TEST(colour_and_opacity_are_carried_through) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid id = add_box(document, "B", origin, {"1", "1", "1"});
    document.shape(id)->set_color("#ff8000");
    document.shape(id)->set_opacity(0.5);
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    const SceneResult result = build_scene(document, evaluator);
    CHECK(result.warnings.empty());
    const SceneShape& shape = result.scene.shapes.front();
    CHECK_NEAR(shape.color[0], 1.0, 1e-6);
    CHECK_NEAR(shape.color[1], 128.0 / 255.0, 1e-6);
    CHECK_NEAR(shape.color[2], 0.0, 1e-6);
    CHECK_NEAR(shape.opacity, 0.5, 1e-12);
}

TEST(an_invalid_colour_falls_back_with_a_warning) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid id = add_box(document, "B", origin, {"1", "1", "1"});
    document.shape(id)->set_color("red");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    const SceneResult result = build_scene(document, evaluator);
    CHECK(result.scene.shapes.size() == 1);
    CHECK(warns_about(result, "shape 'B'"));
    CHECK(warns_about(result, "not #rrggbb"));
}

TEST(a_sphere_is_skipped_with_a_warning) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid sphere = document.add_shape("S", PrimitiveType::Sphere, origin);
    document.shape(sphere)->set_dimensions({"1"});
    add_box(document, "B", origin, {"1", "1", "1"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    const SceneResult result = build_scene(document, evaluator);
    CHECK(result.scene.shapes.size() == 1);
    CHECK(result.scene.shapes.front().name == "B");
    CHECK(warns_about(result, "shape 'S': sphere has no mesh yet"));
}

TEST(a_negative_dimension_is_skipped_with_a_warning) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    add_box(document, "B", origin, {"-1", "1", "1"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    const SceneResult result = build_scene(document, evaluator);
    CHECK(result.scene.shapes.empty());
    CHECK(warns_about(result, "negative"));
}

TEST(an_unevaluated_model_warns_for_each_shape) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    add_box(document, "B", origin, {"1", "1", "1"});
    ModelEvaluator evaluator(document);

    const SceneResult result = build_scene(document, evaluator);
    CHECK(result.scene.shapes.empty());
    CHECK(warns_about(result, "shape 'B': no evaluated dimensions"));
}

TEST(changing_a_parameter_and_rebuilding_changes_the_mesh) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid w = document.add_parameter("w", "2");
    add_box(document, "B", origin, {"w", "1", "1"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(extent_of(build_scene(document, evaluator).scene.shapes.front()).max[0], 2.0, 1e-6);

    document.parameter(w)->set_source("5");
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(extent_of(build_scene(document, evaluator).scene.shapes.front()).max[0], 5.0, 1e-6);
}

TEST(colours_parse_in_either_letter_case) {
    const auto lower = parse_color("#ff0000");
    CHECK(lower.has_value());
    CHECK_NEAR((*lower)[0], 1.0, 1e-6);
    CHECK_NEAR((*lower)[1], 0.0, 1e-6);
    const auto upper = parse_color("#00FF00");
    CHECK(upper.has_value());
    CHECK_NEAR((*upper)[1], 1.0, 1e-6);
}

TEST(bad_colours_do_not_parse) {
    CHECK(!parse_color("").has_value());
    CHECK(!parse_color("red").has_value());
    CHECK(!parse_color("#12345").has_value());
    CHECK(!parse_color("#1234567").has_value());
    CHECK(!parse_color("ff0000x").has_value());
    CHECK(!parse_color("#gg0000").has_value());
}
