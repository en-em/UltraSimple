#include "ui/control_bar.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <utility>

namespace ultrasimple::ui {
namespace {

const BarRow* find_row(const std::vector<BarRow>& rows, const std::string& name) {
    for (const BarRow& row : rows) {
        if (row.name == name) {
            return &row;
        }
    }
    return nullptr;
}

std::string trimmed(const std::string& text) {
    const std::size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const std::size_t end = text.find_last_not_of(" \t\r\n");
    return text.substr(begin, end - begin + 1);
}

const char* widget_word(BarWidget widget) {
    switch (widget) {
        case BarWidget::Slider: return "slider";
        case BarWidget::Field: return "field";
        case BarWidget::Both: break;
    }
    return "both";
}

}  // namespace

std::string format_value(double value) {
    if (value == 0.0) {
        value = 0.0;  // also turns a negative zero into 0
    }
    std::ostringstream stream;
    stream << std::setprecision(12) << value;
    return stream.str();
}

std::pair<double, double> default_range(double value) {
    if (value > 0.0) {
        return {0.0, 2.0 * value};
    }
    if (value < 0.0) {
        return {2.0 * value, 0.0};
    }
    return {0.0, 1.0};
}

bool is_plain_number(const std::string& text) {
    const std::string body = trimmed(text);
    if (body.empty() || body.find_first_not_of("0123456789+-.eE") != std::string::npos) {
        return false;
    }
    const char* begin = body.c_str();
    char* end = nullptr;
    const double value = std::strtod(begin, &end);
    return end == begin + body.size() && std::isfinite(value);
}

ControlBar::ControlBar(std::function<std::uint64_t()> begin_gesture)
    : begin_gesture_(std::move(begin_gesture)) {}

// The range of the slider of `row`: the ends that the pin gives, and for the
// others the default range, chosen once and widened when the value leaves it.
void ControlBar::fit_range(BarRow& row) {
    if (row.given_min.has_value() && row.given_max.has_value()) {
        row.min = *row.given_min;
        row.max = *row.given_max;
    } else {
        auto found = ranges_.find(row.name);
        if (found == ranges_.end()) {
            found = ranges_.emplace(row.name, default_range(row.has_value ? row.value : 0.0)).first;
        }
        std::pair<double, double>& range = found->second;
        if (row.has_value) {
            if (!row.given_min.has_value() && row.value < range.first) {
                range.first = default_range(row.value).first;
            }
            if (!row.given_max.has_value() && row.value > range.second) {
                range.second = default_range(row.value).second;
            }
        }
        row.min = row.given_min.value_or(range.first);
        row.max = row.given_max.value_or(range.second);
    }
    if (!(row.min < row.max)) {
        row.max = row.min + 1.0;
    }
}

void ControlBar::update(const BarData& data) {
    std::vector<BarRow> previous;
    if (data.model == model_) {
        previous = std::move(rows_);
    } else {
        ranges_.clear();
        gesture_ = 0;
    }
    model_ = data.model;
    unpinned_ = data.unpinned;
    rows_.clear();

    for (const BarEntry& entry : data.entries) {
        BarRow row;
        row.name = entry.name;
        row.widget = entry.widget;
        row.given_min = entry.min;
        row.given_max = entry.max;
        row.step = entry.step;
        row.expression = entry.expression;
        row.derived = !is_plain_number(entry.expression);
        row.has_value = entry.value.has_value();
        row.value = entry.value.value_or(0.0);
        row.text = entry.expression;

        const BarRow* old = find_row(previous, entry.name);
        if (old != nullptr) {
            if (old->dragging && !row.derived) {
                row.dragging = true;
                row.has_value = true;
                row.value = old->value;
                row.text = old->text;
            } else if (old->keep_text) {
                row.keep_text = true;
                row.text = old->text;
                row.error = old->error;
            }
        }
        fit_range(row);
        rows_.push_back(std::move(row));
    }
}

void ControlBar::edit_text(std::size_t index, const std::string& text) {
    if (index >= rows_.size()) {
        return;
    }
    rows_[index].text = text;
    rows_[index].keep_text = true;
}

std::optional<BarChange> ControlBar::commit_text(std::size_t index) {
    if (index >= rows_.size()) {
        return std::nullopt;
    }
    BarRow& row = rows_[index];
    const std::string text = trimmed(row.text);
    if (text.empty()) {
        row.error = "enter a value or an expression";
        row.keep_text = true;
        return std::nullopt;
    }
    if (text == row.expression) {
        row.text = row.expression;
        row.keep_text = false;
        row.error.clear();
        return std::nullopt;
    }
    row.text = text;
    row.keep_text = true;
    row.error.clear();
    return BarChange{row.name, text};
}

void ControlBar::cancel_text(std::size_t index) {
    if (index >= rows_.size()) {
        return;
    }
    BarRow& row = rows_[index];
    row.text = row.expression;
    row.keep_text = false;
    row.error.clear();
}

BarChange ControlBar::slide_to(std::size_t index, double value) {
    if (index >= rows_.size() || rows_[index].derived) {
        return {};
    }
    BarRow& row = rows_[index];
    value = std::clamp(value, row.min, row.max);
    if (row.step.has_value() && *row.step > 0.0) {
        value = row.min + std::round((value - row.min) / *row.step) * *row.step;
        value = std::clamp(value, row.min, row.max);
    }
    row.value = value;
    row.has_value = true;
    row.dragging = true;
    row.text = format_value(value);
    row.keep_text = false;
    row.error.clear();
    if (gesture_ == 0 && begin_gesture_) {
        gesture_ = begin_gesture_();
    }
    return BarChange{row.name, row.text};
}

void ControlBar::end_slide(std::size_t index) {
    if (index < rows_.size()) {
        rows_[index].dragging = false;
    }
    const bool any = std::any_of(rows_.begin(), rows_.end(),
                                 [](const BarRow& row) { return row.dragging; });
    if (!any) {
        gesture_ = 0;
    }
}

void ControlBar::report(std::size_t index, bool ok, const std::string& message) {
    if (index >= rows_.size()) {
        return;
    }
    BarRow& row = rows_[index];
    if (ok) {
        row.keep_text = false;
        row.error.clear();
    } else {
        row.keep_text = true;
        row.error = message.empty() ? std::string("the change was refused") : message;
    }
}

std::string ControlBar::pin_line(std::size_t index, BarWidget widget) const {
    if (index >= rows_.size()) {
        return {};
    }
    const BarRow& row = rows_[index];
    std::string line = "pin " + row.name + " " + widget_word(widget);
    if (row.given_min.has_value()) {
        line += " min=" + format_value(*row.given_min);
    }
    if (row.given_max.has_value()) {
        line += " max=" + format_value(*row.given_max);
    }
    if (row.step.has_value()) {
        line += " step=" + format_value(*row.step);
    }
    return line;
}

std::string ControlBar::unpin_line(std::size_t index) const {
    if (index >= rows_.size()) {
        return {};
    }
    return "unpin " + rows_[index].name;
}

}  // namespace ultrasimple::ui
