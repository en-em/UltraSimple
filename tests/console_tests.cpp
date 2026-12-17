#include <string>
#include <vector>

#include "test_framework.hpp"
#include "ui/console.hpp"

using ultrasimple::ui::Console;
using ultrasimple::ui::ConsoleLine;
using ultrasimple::ui::LineKind;
using ultrasimple::ui::opens_field;

TEST(letters_and_digits_open_the_field_when_nothing_else_wants_the_keyboard) {
    CHECK(opens_field('a', false, false, false));
    CHECK(opens_field('Z', false, false, false));
    CHECK(opens_field('7', false, false, false));
}

TEST(other_characters_do_not_open_the_field) {
    CHECK(!opens_field(' ', false, false, false));
    CHECK(!opens_field('-', false, false, false));
    CHECK(!opens_field('(', false, false, false));
    CHECK(!opens_field(0x00e9, false, false, false));  // not ASCII
    CHECK(!opens_field(0, false, false, false));
}

TEST(the_field_does_not_open_when_it_is_open_or_a_widget_or_a_modifier_has_the_keyboard) {
    CHECK(!opens_field('a', true, false, false));
    CHECK(!opens_field('a', false, true, false));
    CHECK(!opens_field('a', false, false, true));
}

TEST(escape_closes_the_field_then_the_overlay_then_the_window) {
    Console console;
    console.open_field();
    console.open_overlay();
    CHECK(console.press_escape() == Console::EscapeAction::ClosedField);
    CHECK(!console.field_open());
    CHECK(console.overlay_open());
    CHECK(console.press_escape() == Console::EscapeAction::ClosedOverlay);
    CHECK(!console.overlay_open());
    CHECK(console.press_escape() == Console::EscapeAction::CloseWindow);
}

TEST(escape_with_only_the_overlay_open_closes_it) {
    Console console;
    console.open_overlay();
    CHECK(console.press_escape() == Console::EscapeAction::ClosedOverlay);
    CHECK(console.press_escape() == Console::EscapeAction::CloseWindow);
}

TEST(text_is_split_into_lines_and_opens_the_overlay) {
    Console console;
    CHECK(!console.overlay_open());
    console.add_text(LineKind::Output, "first\nsecond\n");
    CHECK(console.overlay_open());
    CHECK(console.lines().size() == 2);
    CHECK(console.lines()[0].text == "first");
    CHECK(console.lines()[1].text == "second");
    CHECK(console.lines()[1].kind == LineKind::Output);
}

TEST(a_blank_line_inside_text_is_kept) {
    Console console;
    console.add_text(LineKind::Output, "a\n\nb");
    CHECK(console.lines().size() == 3);
    CHECK(console.lines()[1].text.empty());
}

TEST(empty_text_adds_no_lines) {
    Console console;
    console.add_text(LineKind::Output, "");
    CHECK(console.lines().empty());
}

TEST(adding_lines_keeps_their_kinds) {
    Console console;
    console.add_lines({{LineKind::Command, "box a"}, {LineKind::Error, "no"}});
    CHECK(console.lines().size() == 2);
    CHECK(console.lines()[0].kind == LineKind::Command);
    CHECK(console.lines()[1].kind == LineKind::Error);
}

TEST(only_the_last_thousand_lines_are_kept) {
    Console console;
    for (int i = 0; i < 1500; ++i) {
        console.add_text(LineKind::Output, "line " + std::to_string(i));
    }
    CHECK(console.lines().size() == Console::kMaxLines);
    CHECK(console.lines().front().text == "line 500");
    CHECK(console.lines().back().text == "line 1499");
}

TEST(a_scroll_request_is_reported_once) {
    Console console;
    CHECK(!console.take_scroll_request());
    console.add_text(LineKind::Output, "x");
    CHECK(console.take_scroll_request());
    CHECK(!console.take_scroll_request());
}

TEST(history_walks_back_and_forth_and_returns_to_what_was_typed) {
    Console console;
    console.remember("one");
    console.remember("two");
    console.remember("three");
    CHECK(console.history_up("dra") == "three");
    CHECK(console.history_up("ignored") == "two");
    CHECK(console.history_up("ignored") == "one");
    CHECK(console.history_up("ignored") == "one");  // the oldest stays
    CHECK(console.history_down() == "two");
    CHECK(console.history_down() == "three");
    CHECK(console.history_down() == "dra");
    CHECK(console.history_down().empty());  // not browsing any more
}

TEST(empty_lines_and_repeats_are_not_remembered) {
    Console console;
    console.remember("");
    console.remember("a");
    console.remember("a");
    console.remember("b");
    console.remember("a");
    CHECK(console.history().size() == 3);
}

TEST(history_up_with_no_history_leaves_the_text_alone) {
    Console console;
    CHECK(console.history_up("keep") == "keep");
}

TEST(remembering_a_line_ends_browsing) {
    Console console;
    console.remember("one");
    CHECK(console.history_up("") == "one");
    console.remember("two");
    CHECK(console.history_up("") == "two");
}
