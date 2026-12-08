#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "expr/error.hpp"
#include "expr/lexer.hpp"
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

std::string ref(const Uuid& id) { return "@" + id.str(); }

}  // namespace

TEST(uuid_reference_resolves_a_parameter) {
    Document document;
    const Uuid w = document.add_parameter("w", "4");
    const Uuid h = document.add_parameter("h", ref(w) + " * 2");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 8.0, 1e-12);
}

TEST(uuid_reference_survives_a_rename) {
    Document document;
    const Uuid w = document.add_parameter("w", "4");
    const Uuid h = document.add_parameter("h", ref(w) + " * 2");
    document.rename_entity(w, "width");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 8.0, 1e-12);
}

TEST(uuid_reference_works_when_the_uuid_starts_with_a_digit) {
    Document document;
    Uuid w = document.add_parameter("w", "3");
    while (!(w.str().front() >= '0' && w.str().front() <= '9')) {
        document.remove_entity(w);
        w = document.add_parameter("w", "3");
    }
    const Uuid h = document.add_parameter("h", ref(w) + " + 1");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 4.0, 1e-12);
}

TEST(uuid_reference_can_select_a_shape_field) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape("C1", PrimitiveType::Cuboid, system);
    document.shape(shape)->set_dimensions({"2", "5", "1"});
    const Uuid h = document.add_parameter("h", ref(shape) + ".height");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 5.0, 1e-12);
}

TEST(names_and_uuid_references_can_be_mixed) {
    Document document;
    const Uuid a = document.add_parameter("a", "2");
    document.add_parameter("b", "3");
    const Uuid c = document.add_parameter("c", ref(a) + " * b");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(c).value(), 6.0, 1e-12);
}

TEST(uuid_reference_picks_one_of_two_equal_names) {
    Document document;
    const Uuid first = document.add_parameter("w", "1");
    document.add_parameter("w", "2");
    const Uuid h = document.add_parameter("h", ref(first) + " + 10");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 11.0, 1e-12);
}

TEST(uuid_reference_to_a_deleted_entity_names_it) {
    Document document;
    const Uuid w = document.add_parameter("old_width", "4");
    document.add_parameter("h", ref(w) + " * 2");
    document.remove_entity(w);
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "deleted entity 'old_width'"));
}

TEST(uuid_reference_to_an_unknown_entity_is_reported) {
    Document document;
    document.add_parameter("h", ref(Uuid::generate()) + " * 2");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "no entity with identity"));
}

TEST(malformed_uuid_reference_is_reported) {
    Document document;
    document.add_parameter("h", "@1234 * 2");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "malformed UUID reference"));
}

TEST(uuid_reference_to_a_shape_is_not_a_scalar) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape("C1", PrimitiveType::Cuboid, system);
    document.add_parameter("h", ref(shape) + " + 1");
    ModelEvaluator evaluator(document);
    CHECK(mentions(evaluator.evaluate(), "not a scalar parameter"));
}

TEST(uuid_references_take_part_in_cycle_detection) {
    Document document;
    const Uuid a = document.add_parameter("a", "1");
    const Uuid b = document.add_parameter("b", ref(a) + " + 1");
    document.parameter(a)->set_source(ref(b) + " + 1");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().kind == ultrasimple::expr::ErrorKind::Cycle);
}

TEST(a_bare_at_sign_is_a_parse_error) {
    bool caught = false;
    try {
        (void)ultrasimple::expr::tokenize("@ + 1");
    } catch (const ultrasimple::expr::Error& error) {
        caught = error.kind() == ultrasimple::expr::ErrorKind::Parse;
    }
    CHECK(caught);
}
