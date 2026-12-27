#include <string>
#include <variant>

#include "cmd/command_parser.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::cmd;

namespace {

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

template <typename T>
const T* as(const ParseOutcome& outcome) {
    if (!outcome.command.has_value()) {
        return nullptr;
    }
    return std::get_if<T>(&*outcome.command);
}

}  // namespace

TEST(set_bang_parses_a_path_and_an_expression) {
    const ParseOutcome outcome = parse_line("set! leg.foot.width = 0.3");
    CHECK(outcome.ok());
    const OverrideCommand* command = as<OverrideCommand>(outcome);
    CHECK(command != nullptr);
    if (command != nullptr) {
        CHECK(command->target == "leg.foot.width");
        CHECK(command->expression == "0.3");
    }
}

TEST(set_bang_value_may_use_names_and_operators) {
    const ParseOutcome outcome = parse_line("set! foo.bar.baz.box1.height = param1 * 2 + leg.h");
    CHECK(outcome.ok());
    const OverrideCommand* command = as<OverrideCommand>(outcome);
    CHECK(command != nullptr);
    if (command != nullptr) {
        CHECK(command->target == "foo.bar.baz.box1.height");
        CHECK(command->expression == "param1 * 2 + leg.h");
    }
}

TEST(set_bang_needs_no_space_after_the_verb) {
    const ParseOutcome outcome = parse_line("set!leg.h = 1");
    CHECK(outcome.ok());
    CHECK(as<OverrideCommand>(outcome) != nullptr);
}

TEST(set_bang_with_a_path_that_has_no_submodel_part_points_to_set) {
    const ParseOutcome outcome = parse_line("set! height = 1");
    CHECK(!outcome.ok());
    CHECK(contains(outcome.error, "set!"));
    CHECK(contains(outcome.error, "set height"));
}

TEST(set_bang_refuses_a_vector_value_and_bad_input) {
    CHECK(!parse_line("set! leg.foot.size = (1, 2, 3)").ok());
    CHECK(!parse_line("set! leg.h").ok());
    CHECK(!parse_line("set! leg.h =").ok());
    CHECK(!parse_line("set! = 1").ok());
    CHECK(!parse_line("set! 1leg.h = 1").ok());
    CHECK(!parse_line("set! leg..h = 1").ok());
}

TEST(unset_bang_hide_and_show_take_one_path) {
    const ParseOutcome unset = parse_line("unset! leg.h");
    CHECK(unset.ok());
    const UnsetCommand* unset_command = as<UnsetCommand>(unset);
    CHECK(unset_command != nullptr);
    if (unset_command != nullptr) {
        CHECK(unset_command->target == "leg.h");
    }

    const ParseOutcome hide = parse_line("hide a.b.c");
    CHECK(hide.ok());
    const HideCommand* hide_command = as<HideCommand>(hide);
    CHECK(hide_command != nullptr);
    if (hide_command != nullptr) {
        CHECK(hide_command->target == "a.b.c");
    }

    const ParseOutcome show = parse_line("show a.b.c");
    CHECK(show.ok());
    const ShowCommand* show_command = as<ShowCommand>(show);
    CHECK(show_command != nullptr);
    if (show_command != nullptr) {
        CHECK(show_command->target == "a.b.c");
    }
}

TEST(unset_bang_hide_and_show_refuse_missing_extra_and_bad_arguments) {
    CHECK(!parse_line("unset!").ok());
    CHECK(!parse_line("hide").ok());
    CHECK(!parse_line("show").ok());
    CHECK(!parse_line("hide a.b c.d").ok());
    CHECK(!parse_line("show a.b = 1").ok());
    CHECK(!parse_line("hide a..b").ok());
    CHECK(!parse_line("hide 1a.b").ok());
    CHECK(contains(parse_line("hide").error, "usage"));
}

TEST(unset_without_an_exclamation_mark_is_not_a_command) {
    const ParseOutcome outcome = parse_line("unset leg.h");
    CHECK(!outcome.ok());
    CHECK(contains(outcome.error, "unknown command"));
}

TEST(plain_set_still_parses_a_path_of_any_length) {
    const ParseOutcome outcome = parse_line("set a.b.c.d = 2");
    CHECK(outcome.ok());
    const SetCommand* command = as<SetCommand>(outcome);
    CHECK(command != nullptr);
    if (command != nullptr) {
        CHECK(command->target == "a.b.c.d");
    }
}
