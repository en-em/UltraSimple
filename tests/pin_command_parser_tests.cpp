#include <string>
#include <variant>

#include "cmd/command.hpp"
#include "cmd/command_parser.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::cmd;

namespace {

const PinCommand* as_pin(const ParseOutcome& outcome) {
    if (!outcome.command.has_value()) {
        return nullptr;
    }
    return std::get_if<PinCommand>(&*outcome.command);
}

bool error_mentions(const ParseOutcome& outcome, const std::string& text) {
    return !outcome.ok() && outcome.error.find(text) != std::string::npos;
}

}  // namespace

TEST(pin_with_only_a_name_has_no_options) {
    const ParseOutcome outcome = parse_line("pin width");
    CHECK(outcome.ok());
    const PinCommand* pin = as_pin(outcome);
    CHECK(pin != nullptr);
    if (pin == nullptr) {
        return;
    }
    CHECK(pin->name == "width");
    CHECK(!pin->widget.has_value());
    CHECK(!pin->min.has_value());
    CHECK(!pin->max.has_value());
    CHECK(!pin->step.has_value());
}

TEST(pin_takes_every_option_in_any_order) {
    const ParseOutcome outcome = parse_line("pin w slider step=0.5 max=10 min=0");
    const PinCommand* pin = as_pin(outcome);
    CHECK(pin != nullptr);
    if (pin == nullptr) {
        return;
    }
    CHECK(pin->widget.value() == "slider");
    CHECK(pin->min.value() == 0.0);
    CHECK(pin->max.value() == 10.0);
    CHECK(pin->step.value() == 0.5);
}

TEST(pin_accepts_each_widget_word) {
    for (const std::string widget : {"slider", "field", "both"}) {
        const ParseOutcome outcome = parse_line("pin w " + widget);
        const PinCommand* pin = as_pin(outcome);
        CHECK(pin != nullptr);
        if (pin != nullptr) {
            CHECK(pin->widget.value() == widget);
        }
    }
}

TEST(pin_accepts_negative_and_spaced_numbers) {
    const ParseOutcome outcome = parse_line("pin w   min=-5   max = 2.5");
    const PinCommand* pin = as_pin(outcome);
    CHECK(pin != nullptr);
    if (pin == nullptr) {
        return;
    }
    CHECK(pin->min.value() == -5.0);
    CHECK(pin->max.value() == 2.5);
}

TEST(pin_without_a_name_is_a_usage_error) {
    CHECK(error_mentions(parse_line("pin"), "usage"));
    CHECK(error_mentions(parse_line("pin min=1"), "usage"));
}

TEST(a_widget_word_is_a_legal_parameter_name) {
    const ParseOutcome outcome = parse_line("pin slider min=1");
    const PinCommand* pin = as_pin(outcome);
    CHECK(pin != nullptr);
    if (pin != nullptr) {
        CHECK(pin->name == "slider");
        CHECK(pin->min.value() == 1.0);
        CHECK(!pin->widget.has_value());
    }
}

TEST(pin_rejects_a_bad_name) {
    CHECK(error_mentions(parse_line("pin 2w"), "not a valid name"));
    CHECK(error_mentions(parse_line("pin a.b"), "not a valid name"));
}

TEST(pin_rejects_unknown_options_and_words) {
    CHECK(error_mentions(parse_line("pin w colour=red"), "unknown option 'colour'"));
    CHECK(error_mentions(parse_line("pin w dial"), "unknown option 'dial'"));
}

TEST(pin_rejects_numbers_that_are_not_numbers) {
    CHECK(error_mentions(parse_line("pin w min=abc"), "min must be a number"));
    CHECK(error_mentions(parse_line("pin w max=(1, 2, 3)"), "max must be a number"));
    CHECK(error_mentions(parse_line("pin w step=1x"), "step must be a number"));
    CHECK(error_mentions(parse_line("pin w min="), "missing value"));
}

TEST(pin_rejects_repeated_options) {
    CHECK(error_mentions(parse_line("pin w min=0 min=1"), "min given twice"));
    CHECK(error_mentions(parse_line("pin w max=0 max=1"), "max given twice"));
    CHECK(error_mentions(parse_line("pin w step=1 step=2"), "step given twice"));
    CHECK(error_mentions(parse_line("pin w slider field"), "widget is given twice"));
}

TEST(pin_rejects_a_backwards_range_and_a_flat_step) {
    CHECK(error_mentions(parse_line("pin w min=5 max=1"), "min is above max"));
    CHECK(error_mentions(parse_line("pin w step=0"), "step must be above 0"));
    CHECK(error_mentions(parse_line("pin w step=-1"), "step must be above 0"));
    CHECK(parse_line("pin w min=1 max=1").ok());
}

TEST(unpin_takes_one_name) {
    const ParseOutcome outcome = parse_line("unpin width");
    CHECK(outcome.ok());
    CHECK(outcome.command.has_value());
    if (!outcome.command.has_value()) {
        return;
    }
    const UnpinCommand* unpin = std::get_if<UnpinCommand>(&*outcome.command);
    CHECK(unpin != nullptr);
    if (unpin != nullptr) {
        CHECK(unpin->name == "width");
    }
}

TEST(unpin_without_one_name_is_a_usage_error) {
    CHECK(error_mentions(parse_line("unpin"), "usage: unpin name"));
    CHECK(error_mentions(parse_line("unpin a b"), "usage: unpin name"));
    CHECK(error_mentions(parse_line("unpin a.b"), "not a valid name"));
}
