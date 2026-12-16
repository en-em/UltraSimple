#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/expression_text.hpp"
#include "core/shape.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::core;

namespace {

bool mentions(const RewriteResult& result, const std::string& text) {
    for (const auto& problem : result.unresolved) {
        if (problem.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool mentions(const EvaluationReport& report, const std::string& text) {
    for (const auto& problem : report.problems) {
        if (problem.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(identity_form_reports_a_malformed_identity) {
    Document document;
    document.add_parameter("w", "2");
    const auto result = to_identity_form(document, "@zzz + w");
    CHECK(!result.complete());
    CHECK(mentions(result, "malformed UUID reference '@zzz'"));
    CHECK(result.text.rfind("@zzz + @", 0) == 0);
}

TEST(identity_form_keeps_the_whole_path_after_the_head) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape("C1", PrimitiveType::Box, system);
    const auto result = to_identity_form(document, "C1.height.extra");
    CHECK(result.complete());
    CHECK(result.text == "@" + shape.str() + ".height.extra");
}

TEST(a_path_with_two_fields_is_still_reported_as_nested) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape("C1", PrimitiveType::Box, system);
    document.shape(shape)->set_dimensions({"1", "2", "3"});
    document.add_parameter("h", "C1.height.extra");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "nested reference 'C1.height.extra' is not supported"));
}

TEST(a_malformed_identity_in_a_path_is_reported_by_the_evaluator) {
    Document document;
    document.add_parameter("h", "@1234.height");
    ModelEvaluator evaluator(document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "malformed UUID reference '@1234'"));
}
