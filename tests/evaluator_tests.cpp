#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/qualified_name.hpp"
#include "core/shape.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::QualifiedName;
using ultrasimple::core::Uuid;
using ultrasimple::expr::ErrorKind;

namespace {

Uuid add_cuboid(Document& document, const std::string& name,
                std::vector<std::string> dimensions) {
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape(name, PrimitiveType::Cuboid, system);
    document.shape(shape)->set_dimensions(std::move(dimensions));
    return shape;
}

bool mentions(const ultrasimple::core::EvaluationReport& report, const std::string& text) {
    for (const auto& problem : report.problems) {
        if (problem.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

// ---- QualifiedName ----

TEST(qualified_name_splits_components) {
    const auto name = QualifiedName::parse("C1.height");
    CHECK(name.has_value());
    CHECK(name->components().size() == 2);
    CHECK(name->head() == "C1");
    CHECK(name->tail().head() == "height");
    CHECK(name->is_qualified());
}

TEST(qualified_name_without_dot_is_not_qualified) {
    const auto name = QualifiedName::parse("w");
    CHECK(name.has_value());
    CHECK(!name->is_qualified());
    CHECK(name->tail().empty());
}

TEST(qualified_name_rejects_empty_components) {
    CHECK(!QualifiedName::parse("").has_value());
    CHECK(!QualifiedName::parse("C1..height").has_value());
    CHECK(!QualifiedName::parse("C1.").has_value());
    CHECK(!QualifiedName::parse(".C1").has_value());
}

TEST(qualified_name_round_trips) {
    const auto name = QualifiedName::parse("a.b.c");
    CHECK(name.has_value());
    CHECK(name->to_string() == "a.b.c");
    CHECK(name->tail().to_string() == "b.c");
}

// ---- Evaluation ----

TEST(evaluates_a_literal_parameter) {
    Document document;
    const Uuid w = document.add_parameter("w", "2.5");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(w).value(), 2.5, 1e-12);
    CHECK_NEAR(document.parameter(w)->cached_value().value(), 2.5, 1e-12);
}

TEST(evaluates_a_dependent_parameter) {
    Document document;
    document.add_parameter("w", "2");
    const Uuid h = document.add_parameter("h", "w * 3");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 6.0, 1e-12);
}

TEST(declaration_order_does_not_matter) {
    Document document;
    const Uuid c = document.add_parameter("c", "b + 1");
    document.add_parameter("b", "a * 2");
    document.add_parameter("a", "5");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(c).value(), 11.0, 1e-12);
}

TEST(shape_dimensions_can_use_parameters) {
    Document document;
    document.add_parameter("w", "4");
    const Uuid shape = add_cuboid(document, "C1", {"w", "w / 2", "3"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.dimension_value(shape, 0).value(), 4.0, 1e-12);
    CHECK_NEAR(evaluator.dimension_value(shape, 1).value(), 2.0, 1e-12);
    CHECK_NEAR(evaluator.dimension_value(shape, 2).value(), 3.0, 1e-12);
}

TEST(parameters_can_use_shape_dimensions) {
    Document document;
    add_cuboid(document, "C1", {"2", "3", "4"});
    const Uuid volume = document.add_parameter("volume", "C1.width * C1.height * C1.depth");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(volume).value(), 24.0, 1e-12);
}

TEST(shape_dimensions_can_use_other_shapes) {
    Document document;
    add_cuboid(document, "A", {"2", "3", "4"});
    const Uuid b = add_cuboid(document, "B", {"A.height", "A.height * 2", "1"});
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.dimension_value(b, 0).value(), 3.0, 1e-12);
    CHECK_NEAR(evaluator.dimension_value(b, 1).value(), 6.0, 1e-12);
}

TEST(sphere_and_cone_expose_radius) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid sphere = document.add_shape("S", PrimitiveType::Sphere, system);
    document.shape(sphere)->set_dimensions({"2"});
    const Uuid cone = document.add_shape("K", PrimitiveType::Cone, system);
    document.shape(cone)->set_dimensions({"S.radius * 2", "5"});
    const Uuid total = document.add_parameter("total", "K.radius + K.height");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(total).value(), 9.0, 1e-12);
}

// ---- Failure handling ----

TEST(unknown_name_is_reported_with_its_owner) {
    Document document;
    document.add_parameter("w", "missing + 1");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "parameter 'w'"));
    CHECK(mentions(report, "unknown name 'missing'"));
}

TEST(ambiguous_name_asks_for_a_rename) {
    Document document;
    document.add_parameter("w", "1");
    document.add_parameter("w", "2");
    document.add_parameter("x", "w + 1");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "ambiguous name 'w'"));
    CHECK(mentions(report, "rename"));
}

TEST(cycles_are_reported_by_name_not_by_uuid) {
    Document document;
    document.add_parameter("a", "b + 1");
    document.add_parameter("b", "a + 1");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().kind == ErrorKind::Cycle);
    CHECK(mentions(report, "parameter 'a'"));
    CHECK(mentions(report, "parameter 'b'"));
    CHECK(!mentions(report, "p:"));
}

TEST(self_reference_is_a_cycle) {
    Document document;
    document.add_parameter("a", "a + 1");
    ModelEvaluator evaluator(document);
    CHECK(!evaluator.evaluate().ok());
}

TEST(parse_errors_name_the_source) {
    Document document;
    document.add_parameter("bad", "1 +");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "parameter 'bad'"));
}

TEST(division_by_zero_is_reported) {
    Document document;
    document.add_parameter("w", "1 / 0");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().kind == ErrorKind::DivisionByZero);
}

TEST(failed_evaluation_keeps_the_previous_values) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());

    document.parameter(w)->set_source("1 / 0");
    CHECK(!evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(w).value(), 2.0, 1e-12);
    CHECK_NEAR(document.parameter(w)->cached_value().value(), 2.0, 1e-12);
}

TEST(a_shape_name_alone_is_not_a_scalar) {
    Document document;
    add_cuboid(document, "C1", {"1", "1", "1"});
    document.add_parameter("x", "C1 + 1");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "not a scalar parameter"));
}

TEST(unknown_field_on_a_shape_is_reported) {
    Document document;
    add_cuboid(document, "C1", {"1", "1", "1"});
    document.add_parameter("x", "C1.radius");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "no field 'radius'"));
}

TEST(fields_on_a_parameter_are_rejected) {
    Document document;
    document.add_parameter("w", "1");
    document.add_parameter("x", "w.height");
    ModelEvaluator evaluator(document);
    CHECK(!evaluator.evaluate().ok());
}

TEST(nested_references_are_rejected_for_now) {
    Document document;
    add_cuboid(document, "C1", {"1", "1", "1"});
    document.add_parameter("x", "C1.width.extra");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "nested reference"));
}

TEST(removed_entities_are_not_evaluated) {
    Document document;
    const Uuid a = document.add_parameter("a", "1");
    const Uuid b = document.add_parameter("b", "2");
    document.remove_entity(a);
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK(!evaluator.parameter_value(a).has_value());
    CHECK_NEAR(evaluator.parameter_value(b).value(), 2.0, 1e-12);
}

TEST(renaming_leaves_name_based_expressions_stale) {
    Document document;
    const Uuid w = document.add_parameter("w", "3");
    const Uuid h = document.add_parameter("h", "w * 2");
    document.rename_entity(w, "width");
    // KNOWN LIMITATION: expressions are stored as name text, so a rename is not
    // yet followed by dependents. They report the missing name rather than
    // silently binding to something else. Fixing this means storing UUID
    // references inside expressions and translating names only at the UI.
    ModelEvaluator evaluator(document);
    CHECK(!evaluator.evaluate().ok());
    document.parameter(h)->set_source("width * 2");
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 6.0, 1e-12);
}
