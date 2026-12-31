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

BarData data_of(std::vector<BarEntry> entries) {
    BarData data;
    data.model = "m.usm";
    data.entries = std::move(entries);
    return data;
}

}  // namespace

TEST(a_plain_number_is_recognised) {
    CHECK(is_plain_number("2"));
    CHECK(is_plain_number("-3"));
    CHECK(is_plain_number("2.5"));
    CHECK(is_plain_number("1e3"));
    CHECK(is_plain_number("  4  "));
    CHECK(is_plain_number(".5"));
}

TEST(anything_else_is_not_a_plain_number) {
    CHECK(!is_plain_number(""));
    CHECK(!is_plain_number("   "));
    CHECK(!is_plain_number("w"));
    CHECK(!is_plain_number("w * 3"));
    CHECK(!is_plain_number("2*3"));
    CHECK(!is_plain_number("2 + 3"));
    CHECK(!is_plain_number("(1)"));
    CHECK(!is_plain_number("nan"));
    CHECK(!is_plain_number("inf"));
    CHECK(!is_plain_number("0x10"));
    CHECK(!is_plain_number("1 2"));
    CHECK(!is_plain_number("--3"));
}

TEST(a_derived_row_has_a_field_and_no_slider) {
    ControlBar bar;
    bar.update(data_of({entry("h", "w * 3", 6.0, BarWidget::Both),
                        entry("d", "w + 1", 3.0, BarWidget::Slider),
                        entry("e", "w + 1", 3.0, BarWidget::Field)}));
    for (const BarRow& row : bar.rows()) {
        CHECK(row.derived);
        CHECK(!row.show_slider());
        CHECK(row.show_field());
    }
}

TEST(a_row_with_a_plain_number_keeps_its_slider) {
    ControlBar bar;
    bar.update(data_of({entry("w", "2", 2.0)}));
    CHECK(!bar.rows()[0].derived);
    CHECK(bar.rows()[0].show_slider());
    CHECK(bar.rows()[0].show_field());
}

TEST(a_derived_row_cannot_be_slid) {
    int calls = 0;
    ControlBar bar([&calls]() { return static_cast<std::uint64_t>(++calls); });
    bar.update(data_of({entry("h", "w * 3", 6.0)}));

    const BarChange change = bar.slide_to(0, 4.0);
    CHECK(change.name.empty());
    CHECK(change.text.empty());
    CHECK(calls == 0);
    CHECK(bar.gesture() == 0);
    CHECK(bar.rows()[0].value == 6.0);
    CHECK(bar.rows()[0].text == "w * 3");
    CHECK(!bar.rows()[0].dragging);
}

TEST(typing_in_the_field_of_a_derived_row_still_replaces_the_expression) {
    ControlBar bar;
    bar.update(data_of({entry("h", "w * 3", 6.0)}));
    bar.edit_text(0, "5");
    const std::optional<BarChange> change = bar.commit_text(0);
    CHECK(change.has_value());
    if (change.has_value()) {
        CHECK(change->name == "h");
        CHECK(change->text == "5");
    }
}

TEST(a_row_gets_its_slider_when_it_becomes_a_plain_number) {
    ControlBar bar;
    bar.update(data_of({entry("h", "w * 3", 6.0)}));
    CHECK(!bar.rows()[0].show_slider());

    bar.edit_text(0, "5");
    CHECK(bar.commit_text(0).has_value());
    bar.report(0, true, "");
    bar.update(data_of({entry("h", "5", 5.0)}));
    CHECK(!bar.rows()[0].derived);
    CHECK(bar.rows()[0].show_slider());
}

TEST(a_row_loses_its_slider_when_it_becomes_a_formula) {
    ControlBar bar;
    bar.update(data_of({entry("h", "5", 5.0)}));
    CHECK(bar.rows()[0].show_slider());

    bar.update(data_of({entry("h", "w * 2", 4.0)}));
    CHECK(bar.rows()[0].derived);
    CHECK(!bar.rows()[0].show_slider());
    CHECK(bar.rows()[0].text == "w * 2");
}

TEST(the_menu_lines_of_a_derived_row_still_keep_its_pin) {
    ControlBar bar;
    BarEntry item = entry("h", "w * 3", 6.0);
    item.min = 0.0;
    item.max = 20.0;
    bar.update(data_of({item}));
    CHECK(bar.pin_line(0, BarWidget::Slider) == "pin h slider min=0 max=20");
    CHECK(bar.unpin_line(0) == "unpin h");
}
