#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// What the editing bar decides without any drawing (#84, D58): which widgets a
// pinned parameter has, the range of its slider, the text of its field, and the
// commands that a slider or a field gives. The window only draws what is here
// and passes the user's input back, so all of it can be tested.
namespace ultrasimple::ui {

enum class BarWidget { Slider, Field, Both };

// One pinned parameter of the model that the bar edits, as the editor knows it.
struct BarEntry {
    std::string name;
    std::string expression;       // as the model has it, in the form the user types
    std::optional<double> value;  // what it evaluates to; none if the model does not evaluate
    BarWidget widget{BarWidget::Both};
    std::optional<double> min;
    std::optional<double> max;
    std::optional<double> step;
};

struct BarData {
    std::string model;                 // the file name of the model that the bar edits
    std::vector<BarEntry> entries;     // the pinned parameters, in the order they were pinned
    std::vector<std::string> unpinned; // the other parameters, for the '+' button
};

// One row of the bar, ready to draw.
struct BarRow {
    std::string name;
    BarWidget widget{BarWidget::Both};
    bool has_value{false};
    double value{0.0};
    double min{0.0};  // the range of the slider, always min < max
    double max{1.0};
    std::optional<double> step;
    std::optional<double> given_min;  // what the pin says, kept to write the pin again
    std::optional<double> given_max;
    std::string expression;  // as the model has it
    std::string text;        // what the field holds
    std::string error;       // shown under the row; empty if none
    bool keep_text{false};   // the text is the user's and not yet accepted
    bool dragging{false};    // the slider is being dragged
    // The expression is not a plain number (it reads other parameters, or is a
    // formula). A slider would replace it with a number, so such a row has a
    // field only; typing in the field replaces the expression on purpose.
    bool derived{false};

    // A slider needs a number to stand on, and an expression of its own is not
    // overwritten by a drag; without a slider the field is all there is.
    [[nodiscard]] bool show_slider() const noexcept {
        return widget != BarWidget::Field && has_value && !derived;
    }
    [[nodiscard]] bool show_field() const noexcept {
        return widget != BarWidget::Slider || !has_value || derived;
    }
};

// A command that the bar asks the editor to run: set `name` to `text`.
struct BarChange {
    std::string name;
    std::string text;
};

// A number as text, with no trailing zeros and no negative zero: 2.5, 0, 0.3.
[[nodiscard]] std::string format_value(double value);

// The slider range of a parameter whose pin gives none (D58): 0 to twice the
// value, from twice a negative value to 0, and 0 to 1 for a value of 0.
[[nodiscard]] std::pair<double, double> default_range(double value);

// True if `text` is one plain number such as 2, -3, 2.5 or 1e3, with no names
// and no operators. Spaces around it are ignored.
[[nodiscard]] bool is_plain_number(const std::string& text);

class ControlBar {
public:
    // `begin_gesture` gives a new gesture id; it is called when a slider starts
    // to move, so that the whole drag is one undo step. May be empty (no gesture).
    explicit ControlBar(std::function<std::uint64_t()> begin_gesture = {});

    // Takes the pins as the editor has them now. What the user is doing is kept:
    // a field that holds text not yet accepted, a slider being dragged. A default
    // range is chosen once for a parameter and kept while its value moves, so
    // that the slider does not run away under the mouse; it grows only when the
    // value leaves it. Everything is forgotten when the model is another one.
    void update(const BarData& data);

    [[nodiscard]] const std::string& model() const noexcept { return model_; }
    [[nodiscard]] const std::vector<BarRow>& rows() const noexcept { return rows_; }
    [[nodiscard]] const std::vector<std::string>& unpinned() const noexcept { return unpinned_; }

    // The user typed in the field of row `index`.
    void edit_text(std::size_t index, const std::string& text);

    // The user finished typing (Enter, or left the field). Returns the change to
    // run; none if the text is empty (the row gets an error) or is what the model
    // has already.
    [[nodiscard]] std::optional<BarChange> commit_text(std::size_t index);

    // The user gave up (Escape): the field shows the model's text again.
    void cancel_text(std::size_t index);

    // The slider of row `index` was moved to `value`. The value is brought into
    // the range and to the step, and the change to run is returned. The first
    // move of a drag begins a gesture. A derived row has no slider: the change
    // is empty (no name) and nothing happens.
    [[nodiscard]] BarChange slide_to(std::size_t index, double value);

    // The user let go of the slider. When no slider is down, the gesture ends.
    void end_slide(std::size_t index);

    // The gesture of the drag in progress; 0 if none.
    [[nodiscard]] std::uint64_t gesture() const noexcept { return gesture_; }

    // How the command for row `index` went. A refusal keeps what the user typed
    // and shows `message` under the row; a success clears both.
    void report(std::size_t index, bool ok, const std::string& message);

    // The lines for the right-click menu of row `index`: pin the parameter again
    // with another widget (keeping its range and step), or take the pin away.
    [[nodiscard]] std::string pin_line(std::size_t index, BarWidget widget) const;
    [[nodiscard]] std::string unpin_line(std::size_t index) const;

private:
    void fit_range(BarRow& row);

    std::function<std::uint64_t()> begin_gesture_;
    std::string model_;
    std::vector<BarRow> rows_;
    std::vector<std::string> unpinned_;
    std::map<std::string, std::pair<double, double>> ranges_;  // the default ranges, by name
    std::uint64_t gesture_{0};
};

}  // namespace ultrasimple::ui
