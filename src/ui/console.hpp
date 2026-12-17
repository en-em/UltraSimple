#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <vector>

namespace ultrasimple::ui {

enum class LineKind {
    Command,   // a line the user typed, echoed
    Output,    // what a command printed
    Error,     // a command failed
    Note,      // a warning or hint
    Question,  // a question the next typed line answers
};

struct ConsoleLine {
    LineKind kind = LineKind::Output;
    std::string text;
};

// True if typing `character` should open the command field: a letter or digit
// (ASCII), while the field is closed, no widget wants the keyboard and no
// control, alt or super key is held.
[[nodiscard]] bool opens_field(unsigned int character, bool field_open,
                               bool widget_wants_keyboard, bool modifier_down) noexcept;

// What the command field and the output overlay remember and decide. It holds
// no graphics state, so it can be tested without a window.
class Console {
public:
    static constexpr std::size_t kMaxLines = 1000;

    enum class EscapeAction {
        ClosedField,    // the first Escape
        ClosedOverlay,  // the second
        CloseWindow,    // nothing else was open
    };

    [[nodiscard]] bool field_open() const noexcept { return field_open_; }
    [[nodiscard]] bool overlay_open() const noexcept { return overlay_open_; }
    void open_field() noexcept { field_open_ = true; }
    void close_field() noexcept { field_open_ = false; }
    void open_overlay() noexcept { overlay_open_ = true; }
    void close_overlay() noexcept { overlay_open_ = false; }

    // Escape closes the field first, then the overlay, and only then asks for
    // the window to close.
    EscapeAction press_escape() noexcept;

    // Adds text to the output, one entry per line, opens the overlay and asks
    // it to scroll to the end. Only the last kMaxLines lines are kept.
    void add_text(LineKind kind, const std::string& text);
    void add_lines(const std::vector<ConsoleLine>& lines);

    [[nodiscard]] const std::deque<ConsoleLine>& lines() const noexcept { return lines_; }

    // True once after lines were added.
    [[nodiscard]] bool take_scroll_request() noexcept;

    // Commands typed so far. Empty lines and a repeat of the last line are not
    // remembered. `history_up` moves to older lines (keeping what was being
    // typed), `history_down` to newer ones and finally back to what was being
    // typed; both return the text the field should show.
    void remember(const std::string& line);
    [[nodiscard]] std::string history_up(const std::string& current);
    [[nodiscard]] std::string history_down();
    void stop_browsing_history() noexcept { browsing_ = false; }
    [[nodiscard]] const std::vector<std::string>& history() const noexcept { return history_; }

private:
    bool field_open_ = false;
    bool overlay_open_ = false;
    bool scroll_requested_ = false;
    std::deque<ConsoleLine> lines_;

    std::vector<std::string> history_;
    bool browsing_ = false;
    std::size_t position_ = 0;
    std::string draft_;
};

}  // namespace ultrasimple::ui
