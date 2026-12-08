#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "expr/error.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::EvaluationReport;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;

namespace {

bool mentions(const EvaluationReport& report, const std::string& text) {
    for (const auto& problem : report.problems) {
        if (problem.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

Uuid add_box(Document& document, const std::string& name) {
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape(name, PrimitiveType::Box, system);
    document.shape(shape)->set_dimensions({"1", "2", "3"});
    return shape;
}

}  // namespace

TEST(the_default_coordinate_system_is_the_identity) {
    const Document document;
    const Uuid origin = document.resolve("origin").value();
    const std::vector<std::string> zeros{"0", "0", "0"};
    CHECK(document.coordinate_system(origin)->shift() == zeros);
    CHECK(document.coordinate_system(origin)->rotate() == zeros);
}

TEST(a_new_document_with_a_box_evaluates) {
    Document document;
    add_box(document, "B1");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
}

TEST(a_shape_position_is_checked_by_the_evaluator) {
    Document document;
    const Uuid box = add_box(document, "B1");
    document.shape(box)->set_position({"0", "missing", "0"});
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "shape 'B1' position y"));
    CHECK(mentions(report, "unknown name 'missing'"));
}

TEST(a_shape_position_may_use_parameters) {
    Document document;
    document.add_parameter("a", "2");
    const Uuid box = add_box(document, "B1");
    document.shape(box)->set_position({"a", "a * 2", "B1.height"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
}

TEST(a_position_division_by_zero_is_reported) {
    Document document;
    const Uuid box = add_box(document, "B1");
    document.shape(box)->set_position({"1 / 0", "0", "0"});
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().kind == ultrasimple::expr::ErrorKind::DivisionByZero);
}

TEST(a_coordinate_system_shift_is_checked_by_the_evaluator) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid lifted = document.add_coordinate_system("lifted", origin);
    document.coordinate_system(lifted)->set_shift({"0", "0", "nope"});
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "coordinate system 'lifted' shift z"));
    CHECK(mentions(report, "unknown name 'nope'"));
}

TEST(a_coordinate_system_rotation_may_use_parameters_and_functions) {
    Document document;
    document.add_parameter("angle", "30");
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid tilted = document.add_coordinate_system("tilted", origin);
    document.coordinate_system(tilted)->set_rotate({"angle", "0", "asin(0.5)"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
}

TEST(a_coordinate_system_expression_error_names_the_axis) {
    Document document;
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid bad = document.add_coordinate_system("bad", origin);
    document.coordinate_system(bad)->set_rotate({"1 +", "0", "0"});
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "coordinate system 'bad' rotate x"));
}

TEST(the_cuboid_alias_is_the_same_as_box) {
    CHECK(PrimitiveType::Cuboid == PrimitiveType::Box);
}
