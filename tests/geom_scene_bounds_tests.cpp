#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "geom/scene.hpp"
#include "geom/scene_bounds.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
using ultrasimple::geom::build_scene;
using ultrasimple::geom::scene_bounds;

TEST(an_empty_scene_has_no_bounds) {
    const ultrasimple::geom::Scene scene;
    CHECK(!scene_bounds(scene).valid);
}

TEST(the_bounds_of_a_placed_box_are_in_world_coordinates) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid id = document.add_shape("B", PrimitiveType::Box, origin);
    document.shape(id)->set_dimensions({"2", "3", "4"});  // width, height, depth
    document.shape(id)->set_position({"1", "2", "3"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    const auto bounds = scene_bounds(build_scene(document, evaluator).scene);
    CHECK(bounds.valid);
    CHECK_NEAR(bounds.min.x, 1.0, 1e-5);
    CHECK_NEAR(bounds.min.y, 2.0, 1e-5);
    CHECK_NEAR(bounds.min.z, 3.0, 1e-5);
    CHECK_NEAR(bounds.max.x, 3.0, 1e-5);  // + width
    CHECK_NEAR(bounds.max.y, 6.0, 1e-5);  // + depth
    CHECK_NEAR(bounds.max.z, 6.0, 1e-5);  // + height
}

TEST(the_bounds_cover_every_shape) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid a = document.add_shape("A", PrimitiveType::Box, origin);
    document.shape(a)->set_dimensions({"1", "1", "1"});
    const Uuid b = document.add_shape("B", PrimitiveType::Box, origin);
    document.shape(b)->set_dimensions({"1", "1", "1"});
    document.shape(b)->set_position({"10", "0", "0"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    const auto bounds = scene_bounds(build_scene(document, evaluator).scene);
    CHECK_NEAR(bounds.min.x, 0.0, 1e-5);
    CHECK_NEAR(bounds.max.x, 11.0, 1e-5);
}
