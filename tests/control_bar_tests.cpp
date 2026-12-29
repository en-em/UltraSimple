#include <cstdint>
#include <optional>
#include <string>

#include "test_framework.hpp"
#include "ui/control_bar.hpp"

using namespace ultrasimple::ui;

namespace {

BarEntry entry(const std::string& name, const std::string& expression,
               std::optional<double> value, BarWidget widget = BarWidget::Both) {
    BarEntry item;
    item.name = name;
    item.expression = expression;
    item.value = value;
    item.widget = widget;
    return item;
}

BarData data_of(std::vector<BarEntry> entries, const std::string& model = "m.usm") {
    BarData data;
    data.model = model;
    data.entries = std::move(entries);
    return data;
}

}  // namespace

TEST(the_default_range_is_zero_to_twice_the_value) {
    CHECK(default_range(2.0) == std::make_pair(0.0, 4.0));
    CHECK(default_range(-3.0) == std::make_pair(-6.0, 0.0));
    CHECK(default_range(0.0) == std::make_pair(0.0, 1.0));
}

TEST(numbers_are_written_without_trailing_zeros) {
    CHECK(format_value(2.5) == "2.5");
    CHECK(format_value(4.0) == "4");
    CHECK(format_value(0.1 * 3.0) == "0.3");
    CHECK(format_value(-0.0) == "0");
    CHECK(format_value(-1.25) == "-1.25");
}

TEST(update_makes_a_row_for_each_pin) {
    ControlBar bar;
    BarData data = data_of({entry("w", "2", 2.0), entry("h", "w * 3", 6.0, BarWidget::Slider)});
    data.unpinned = {"d"};
    bar.update(data);

    CHECK(bar.model() == "m.usm");
    CHECK(bar.rows().size() == 2);
    CHECK(bar.rows()[0].name == "w");
    CHECK(bar.rows()[0].text == "2");
    CHECK(bar.rows()[1].text == "w * 3");
    CHECK(bar.rows()[1].value == 6.0);
    CHECK(bar.unpinned().size() == 1);
    CHECK(bar.unpinned()[0] == "d");
}

TEST(the_range_of_the_pin_is_used_when_it_gives_both_ends) {
    ControlBar bar;
    BarEntry item = entry("w", "2", 2.0);
    item.min = 1.0;
    item.max = 9.0;
    bar.update(data_of({item}));
    CHECK(bar.rows()[0].min == 1.0);
    CHECK(bar.rows()[0].max == 9.0);
}

TEST(a_pin_with_one_end_takes_the_other_from_the_default) {
    ControlBar bar;
    BarEntry only_min = entry("w", "2", 2.0);
    only_min.min = 1.0;
    bar.update(data_of({only_min}));
    CHECK(bar.rows()[0].min == 1.0);
    CHECK(bar.rows()[0].max == 4.0);

    ControlBar other;
    BarEntry high_min = entry("w", "2", 2.0);
    high_min.min = 10.0;
    other.update(data_of({high_min}));
    CHECK(other.rows()[0].min == 10.0);
    CHECK(other.rows()[0].max == 11.0);
}

TEST(the_default_range_stays_while_the_value_moves_inside_it) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    CHECK(bar.rows()[0].max == 4.0);
    bar.update(data_of({entry("w", "3", 3.0)}));
    CHECK(bar.rows()[0].min == 0.0);
    CHECK(bar.rows()[0].max == 4.0);
    bar.update(data_of({entry("w", "1", 1.0)}));
    CHECK(bar.rows()[0].max == 4.0);
}

TEST(the_default_range_grows_when_the_value_leaves_it) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.update(data_of({entry("w", "5", 5.0)}));
    CHECK(bar.rows()[0].max == 10.0);
    bar.update(data_of({entry("w", "-3", -3.0)}));
    CHECK(bar.rows()[0].min == -6.0);
    CHECK(bar.rows()[0].max == 10.0);
}

TEST(another_model_forgets_the_ranges) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}, "a.usm"));
    bar.update(data_of({entry("w", "20", 20.0)}, "a.usm"));
    CHECK(bar.rows()[0].max == 40.0);
    bar.update(data_of({entry("w", "2", 2.0)}, "b.usm"));
    CHECK(bar.rows()[0].max == 4.0);
}

TEST(widgets_follow_the_pin_and_the_value) {
    ControlBar bar;
    bar.update(data_of({entry("a", "1", 1.0, BarWidget::Slider),
                        entry("b", "1", 1.0, BarWidget::Field),
                        entry("c", "1", 1.0, BarWidget::Both),
                        entry("d", "x", std::nullopt, BarWidget::Slider)}));
    CHECK(bar.rows()[0].show_slider());
    CHECK(!bar.rows()[0].show_field());
    CHECK(!bar.rows()[1].show_slider());
    CHECK(bar.rows()[1].show_field());
    CHECK(bar.rows()[2].show_slider());
    CHECK(bar.rows()[2].show_field());
    CHECK(!bar.rows()[3].show_slider());
    CHECK(bar.rows()[3].show_field());
}

TEST(sliding_gives_the_value_as_text_and_keeps_it_in_the_range) {
    ControlBar bar;
    BarEntry item = entry("w", "2", 2.0);
    item.min = 0.0;
    item.max = 10.0;
    bar.update(data_of({item}));

    const BarChange change = bar.slide_to(0, 3.25);
    CHECK(change.name == "w");
    CHECK(change.text == "3.25");
    CHECK(bar.rows()[0].value == 3.25);
    CHECK(bar.rows()[0].text == "3.25");

    CHECK(bar.slide_to(0, 12.0).text == "10");
    CHECK(bar.slide_to(0, -4.0).text == "0");
}

TEST(sliding_goes_to_the_step) {
    ControlBar bar;
    BarEntry item = entry("w", "2", 2.0);
    item.min = 0.0;
    item.max = 10.0;
    item.step = 0.5;
    bar.update(data_of({item}));
    CHECK(bar.slide_to(0, 3.3).text == "3.5");
    CHECK(bar.slide_to(0, 3.2).text == "3");
    CHECK(bar.slide_to(0, 9.9).text == "10");
}

TEST(a_drag_is_one_gesture_and_the_next_drag_is_another) {
    int calls = 0;
    ControlBar bar([&calls]() { return static_cast<std::uint64_t>(++calls); });
    bar.update(data_of({entry("w", "2", 2.0)}));
    CHECK(bar.gesture() == 0);

    (void)bar.slide_to(0, 1.0);
    (void)bar.slide_to(0, 1.5);
    (void)bar.slide_to(0, 2.5);
    CHECK(calls == 1);
    CHECK(bar.gesture() == 1);

    bar.end_slide(0);
    CHECK(bar.gesture() == 0);

    (void)bar.slide_to(0, 3.0);
    CHECK(calls == 2);
    CHECK(bar.gesture() == 2);
}

TEST(a_bar_without_a_gesture_source_still_slides) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    CHECK(bar.slide_to(0, 1.0).text == "1");
    CHECK(bar.gesture() == 0);
}

TEST(a_slider_that_is_being_dragged_keeps_its_value_through_an_update) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    (void)bar.slide_to(0, 3.5);
    bar.update(data_of({entry("w", "3.4", 3.4)}));
    CHECK(bar.rows()[0].dragging);
    CHECK(bar.rows()[0].value == 3.5);

    bar.end_slide(0);
    bar.update(data_of({entry("w", "3.5", 3.5)}));
    CHECK(!bar.rows()[0].dragging);
    CHECK(bar.rows()[0].text == "3.5");
}

TEST(typed_text_is_kept_through_an_update) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.edit_text(0, "w2 * 3");
    bar.update(data_of({entry("w", "2", 2.0)}));
    CHECK(bar.rows()[0].text == "w2 * 3");
    CHECK(bar.rows()[0].keep_text);
}

TEST(committing_new_text_gives_a_change) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.edit_text(0, "  7 * 2  ");
    const std::optional<BarChange> change = bar.commit_text(0);
    CHECK(change.has_value());
    if (change.has_value()) {
        CHECK(change->name == "w");
        CHECK(change->text == "7 * 2");
    }
}

TEST(committing_the_text_the_model_has_gives_nothing) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.edit_text(0, "2");
    CHECK(!bar.commit_text(0).has_value());
    CHECK(!bar.rows()[0].keep_text);
    CHECK(bar.rows()[0].error.empty());
}

TEST(committing_empty_text_is_an_error_and_keeps_the_text) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.edit_text(0, "   ");
    CHECK(!bar.commit_text(0).has_value());
    CHECK(!bar.rows()[0].error.empty());
    CHECK(bar.rows()[0].keep_text);
}

TEST(a_refusal_keeps_the_text_and_shows_the_reason) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.edit_text(0, "nothing");
    CHECK(bar.commit_text(0).has_value());
    bar.report(0, false, "unknown name: nothing");
    CHECK(bar.rows()[0].error == "unknown name: nothing");

    bar.update(data_of({entry("w", "2", 2.0)}));
    CHECK(bar.rows()[0].text == "nothing");
    CHECK(bar.rows()[0].error == "unknown name: nothing");
}

TEST(a_refusal_without_a_reason_still_says_something) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.report(0, false, "");
    CHECK(!bar.rows()[0].error.empty());
}

TEST(a_success_clears_the_error_and_takes_the_models_text) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.edit_text(0, "nothing");
    bar.report(0, false, "unknown name");
    bar.edit_text(0, "5");
    CHECK(bar.commit_text(0).has_value());
    bar.report(0, true, "");
    bar.update(data_of({entry("w", "5", 5.0)}));
    CHECK(bar.rows()[0].text == "5");
    CHECK(bar.rows()[0].error.empty());
    CHECK(!bar.rows()[0].keep_text);
}

TEST(cancelling_brings_back_the_models_text) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.edit_text(0, "junk");
    bar.report(0, false, "bad");
    bar.cancel_text(0);
    CHECK(bar.rows()[0].text == "2");
    CHECK(bar.rows()[0].error.empty());
    CHECK(!bar.rows()[0].keep_text);
}

TEST(a_failed_slide_leaves_the_text_and_the_error_after_the_drag) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    (void)bar.slide_to(0, 3.0);
    bar.report(0, false, "the model would no longer evaluate");
    bar.end_slide(0);
    bar.update(data_of({entry("w", "2", 2.0)}));
    CHECK(bar.rows()[0].value == 2.0);
    CHECK(bar.rows()[0].error == "the model would no longer evaluate");
}

TEST(the_menu_lines_keep_the_range_and_the_step_of_the_pin) {
    ControlBar bar;
    BarEntry item = entry("w", "2", 2.0);
    item.min = 0.0;
    item.max = 10.0;
    item.step = 0.5;
    BarEntry plain = entry("h", "3", 3.0);
    bar.update(data_of({item, plain}));

    CHECK(bar.pin_line(0, BarWidget::Slider) == "pin w slider min=0 max=10 step=0.5");
    CHECK(bar.pin_line(0, BarWidget::Field) == "pin w field min=0 max=10 step=0.5");
    CHECK(bar.pin_line(1, BarWidget::Both) == "pin h both");
    CHECK(bar.unpin_line(1) == "unpin h");
}

TEST(a_row_that_is_not_there_is_ignored) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    bar.edit_text(5, "x");
    CHECK(!bar.commit_text(5).has_value());
    bar.cancel_text(5);
    bar.report(5, false, "x");
    bar.end_slide(5);
    CHECK(bar.slide_to(5, 1.0).name.empty());
    CHECK(bar.pin_line(5, BarWidget::Both).empty());
    CHECK(bar.unpin_line(5).empty());
}
