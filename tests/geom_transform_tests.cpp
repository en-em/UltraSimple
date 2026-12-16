#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "geom/transform.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
using ultrasimple::geom::shape_matrix;
using ultrasimple::geom::world_matrix;

namespace {

constexpr double kTolerance = 1e-9;

Uuid add_system(Document& document, const std::string& name, const Uuid& parent,
                std::vector<std::string> shift, std::vector<std::string> rotate) {
    const Uuid id = document.add_coordinate_system(name, parent);
    document.coordinate_system(id)->set_shift(std::move(shift));
    document.coordinate_system(id)->set_rotate(std::move(rotate));
    return id;
}

}  // namespace

TEST(the_root_system_has_the_identity_matrix) {
    Document document;
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    const auto origin = document.resolve_or_throw("origin");
    const auto result = world_matrix(document, evaluator, origin);
    CHECK(result.matrix.has_value());
    const auto point = result.matrix->transform_point({1, 2, 3});
    CHECK_NEAR(point.x, 1.0, kTolerance);
    CHECK_NEAR(point.y, 2.0, kTolerance);
    CHECK_NEAR(point.z, 3.0, kTolerance);
}

TEST(an_unevaluated_model_gives_an_error_and_no_matrix) {
    Document document;
    ModelEvaluator evaluator(document);
    const auto result = world_matrix(document, evaluator, document.resolve_or_throw("origin"));
    CHECK(!result.matrix.has_value());
    CHECK(result.error.find("no evaluated") != std::string::npos);
}

TEST(an_unknown_system_is_reported) {
    Document document;
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    const auto result = world_matrix(document, evaluator, Uuid::generate());
    CHECK(!result.matrix.has_value());
    CHECK(result.error.find("unknown coordinate system") != std::string::npos);
}

TEST(a_chain_of_systems_multiplies_from_the_root) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid a = add_system(document, "a", origin, {"10", "0", "0"}, {"0", "0", "90"});
    const Uuid b = add_system(document, "b", a, {"1", "0", "0"}, {"0", "0", "0"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    const auto result = world_matrix(document, evaluator, b);
    CHECK(result.matrix.has_value());
    const auto point = result.matrix->transform_point({0, 0, 0});
    CHECK_NEAR(point.x, 10.0, kTolerance);
    CHECK_NEAR(point.y, 1.0, kTolerance);
    CHECK_NEAR(point.z, 0.0, kTolerance);
}

TEST(shift_and_rotation_expressions_use_parameters) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    document.add_parameter("d", "5");
    document.add_parameter("angle", "90");
    const Uuid a = add_system(document, "a", origin, {"d", "0", "0"}, {"0", "0", "angle"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    const auto result = world_matrix(document, evaluator, a);
    CHECK(result.matrix.has_value());
    const auto point = result.matrix->transform_point({1, 0, 0});
    CHECK_NEAR(point.x, 5.0, kTolerance);
    CHECK_NEAR(point.y, 1.0, kTolerance);
}

TEST(a_shape_position_is_added_in_its_systems_frame) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid c = add_system(document, "c", origin, {"10", "0", "0"}, {"0", "0", "90"});
    const Uuid shape = document.add_shape("B", PrimitiveType::Box, c);
    document.shape(shape)->set_dimensions({"1", "1", "1"});
    document.shape(shape)->set_position({"1", "2", "3"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    const auto result = shape_matrix(document, evaluator, shape);
    CHECK(result.matrix.has_value());
    // (1,2,3) rotated 90 degrees about Z is (-2,1,3); then shifted by (10,0,0).
    const auto point = result.matrix->transform_point({0, 0, 0});
    CHECK_NEAR(point.x, 8.0, kTolerance);
    CHECK_NEAR(point.y, 1.0, kTolerance);
    CHECK_NEAR(point.z, 3.0, kTolerance);
}

TEST(an_unknown_shape_is_reported) {
    Document document;
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    const auto result = shape_matrix(document, evaluator, Uuid::generate());
    CHECK(!result.matrix.has_value());
    CHECK(result.error.find("unknown shape") != std::string::npos);
}
