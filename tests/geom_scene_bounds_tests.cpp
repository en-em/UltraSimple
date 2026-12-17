#include <filesystem>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "geom/scene.hpp"
#include "geom/scene_bounds.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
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

TEST(the_shape_total_counts_undrawn_shapes_and_those_inside_submodels) {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "ultrasimple_shape_total_test";
    fs::remove_all(folder);
    fs::create_directories(folder);

    Document child;
    const Uuid child_origin = child.resolve_or_throw("origin");
    for (const char* name : {"c1", "c2"}) {
        const Uuid id = child.add_shape(name, PrimitiveType::Box, child_origin);
        child.shape(id)->set_dimensions({"1", "1", "1"});
    }
    ultrasimple::io::write_text_file_atomic(
        folder / "child.usm", ultrasimple::io::to_json_text(ultrasimple::io::snapshot(child)));

    Document container;
    const Uuid origin = container.resolve_or_throw("origin");
    const Uuid fine = container.add_shape("fine", PrimitiveType::Box, origin);
    container.shape(fine)->set_dimensions({"1", "1", "1"});
    const Uuid negative = container.add_shape("negative", PrimitiveType::Box, origin);
    container.shape(negative)->set_dimensions({"-1", "1", "1"});  // not drawn
    container.add_submodel("leg", "child.usm", origin);
    container.add_submodel("gone", "missing.usm", origin);  // adds nothing
    ModelEvaluator evaluator(container);
    CHECK(evaluator.evaluate().ok());

    const auto result = build_scene(container, evaluator, folder / "main.usm");
    CHECK(result.scene.shapes.size() == 3);  // fine, leg/c1, leg/c2
    CHECK(result.scene.shape_total == 4);    // and the negative one
}
