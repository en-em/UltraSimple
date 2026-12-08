#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/expression_text.hpp"
#include "core/shape.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
using namespace ultrasimple::core;

namespace {

std::string ref(const Uuid& id) { return "@" + id.str(); }

bool mentions(const RewriteResult& result, const std::string& text) {
    for (const auto& problem : result.unresolved) {
        if (problem.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(a_name_becomes_an_identity_reference) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const auto result = to_identity_form(document, "w");
    CHECK(result.complete());
    CHECK(result.text == ref(w));
}

TEST(spacing_and_operators_are_preserved) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const Uuid h = document.add_parameter("h", "3");
    const auto result = to_identity_form(document, "  w*2 +  ( h / 4 ) ");
    CHECK(result.text == "  " + ref(w) + "*2 +  ( " + ref(h) + " / 4 ) ");
}

TEST(a_qualified_name_keeps_its_field) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape("C1", PrimitiveType::Cuboid, system);
    const auto result = to_identity_form(document, "C1.height * 2");
    CHECK(result.complete());
    CHECK(result.text == ref(shape) + ".height * 2");
}

TEST(function_names_are_not_treated_as_references) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    document.add_parameter("sqrt", "9");
    const auto result = to_identity_form(document, "sqrt(w) + sin(30)");
    CHECK(result.complete());
    CHECK(result.text == "sqrt(" + ref(w) + ") + sin(30)");
}

TEST(numbers_and_exponents_are_untouched) {
    Document document;
    document.add_parameter("e", "1");
    const auto result = to_identity_form(document, "1.5e3 + .25");
    CHECK(result.complete());
    CHECK(result.text == "1.5e3 + .25");
}

TEST(identity_references_are_kept_as_they_are) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const std::string text = ref(w) + " * 2";
    const auto result = to_identity_form(document, text);
    CHECK(result.complete());
    CHECK(result.text == text);
}

TEST(identity_form_is_idempotent) {
    Document document;
    document.add_parameter("w", "2");
    const auto once = to_identity_form(document, "w * w + 1");
    const auto twice = to_identity_form(document, once.text);
    CHECK(once.text == twice.text);
}

TEST(an_unknown_name_stays_and_is_reported) {
    Document document;
    document.add_parameter("w", "2");
    const auto result = to_identity_form(document, "w + missing");
    CHECK(!result.complete());
    CHECK(mentions(result, "unknown name 'missing'"));
    CHECK(result.text.find("+ missing") != std::string::npos);
    CHECK(result.text.front() == '@');
}

TEST(an_ambiguous_name_stays_and_is_reported) {
    Document document;
    document.add_parameter("w", "1");
    document.add_parameter("w", "2");
    const auto result = to_identity_form(document, "w + 1");
    CHECK(!result.complete());
    CHECK(mentions(result, "ambiguous name 'w'"));
    CHECK(result.text == "w + 1");
}

TEST(text_that_does_not_tokenise_is_returned_unchanged) {
    Document document;
    document.add_parameter("w", "2");
    const auto result = to_identity_form(document, "w $ 2");
    CHECK(!result.complete());
    CHECK(result.text == "w $ 2");
}

TEST(an_empty_expression_is_fine) {
    const Document document;
    const auto result = to_identity_form(document, "");
    CHECK(result.complete());
    CHECK(result.text.empty());
}

TEST(display_form_shows_current_names) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape("C1", PrimitiveType::Cuboid, system);
    const std::string stored = ref(w) + " * " + ref(shape) + ".height";
    const auto result = to_display_form(document, stored);
    CHECK(result.complete());
    CHECK(result.text == "w * C1.height");
}

TEST(display_form_follows_a_rename) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const std::string stored = to_identity_form(document, "w * 3").text;
    document.rename_entity(w, "width");
    CHECK(to_display_form(document, stored).text == "width * 3");
}

TEST(display_form_keeps_a_deleted_reference) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const std::string stored = ref(w) + " + 1";
    document.remove_entity(w);
    const auto result = to_display_form(document, stored);
    CHECK(!result.complete());
    CHECK(result.text == stored);
    CHECK(mentions(result, "deleted or unknown"));
}

TEST(display_form_keeps_a_reference_with_an_ambiguous_name) {
    Document document;
    const Uuid first = document.add_parameter("w", "1");
    document.add_parameter("w", "2");
    const std::string stored = ref(first) + " + 1";
    const auto result = to_display_form(document, stored);
    CHECK(!result.complete());
    CHECK(result.text == stored);
    CHECK(mentions(result, "ambiguous"));
}

TEST(display_form_keeps_a_reference_whose_name_is_not_an_identifier) {
    Document document;
    const Uuid part = document.add_parameter("my part", "1");
    const std::string stored = ref(part) + " + 1";
    const auto result = to_display_form(document, stored);
    CHECK(!result.complete());
    CHECK(result.text == stored);
    CHECK(mentions(result, "cannot be written"));
}

TEST(display_form_reports_a_malformed_reference) {
    const Document document;
    const auto result = to_display_form(document, "@1234 + 1");
    CHECK(!result.complete());
    CHECK(result.text == "@1234 + 1");
}

TEST(display_form_leaves_names_alone) {
    Document document;
    document.add_parameter("w", "2");
    const auto result = to_display_form(document, "w * 2");
    CHECK(result.complete());
    CHECK(result.text == "w * 2");
}

TEST(identity_form_survives_a_rename_when_evaluated) {
    Document document;
    const Uuid w = document.add_parameter("w", "4");
    const Uuid h = document.add_parameter("h", "w * 2");
    document.parameter(h)->set_source(to_identity_form(document, "w * 2").text);
    document.rename_entity(w, "width");
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 8.0, 1e-12);
}

TEST(plain_identifier_rules) {
    CHECK(is_plain_identifier("w"));
    CHECK(is_plain_identifier("_x1"));
    CHECK(is_plain_identifier("C15"));
    CHECK(!is_plain_identifier(""));
    CHECK(!is_plain_identifier("1abc"));
    CHECK(!is_plain_identifier("my part"));
    CHECK(!is_plain_identifier("a.b"));
    CHECK(!is_plain_identifier("w-1"));
}
