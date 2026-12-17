#include "ui/console.hpp"

#include <cctype>

namespace ultrasimple::ui {

bool opens_field(unsigned int character, bool field_open, bool widget_wants_keyboard,
                 bool modifier_down) noexcept {
    if (field_open || widget_wants_keyboard || modifier_down) {
        return false;
    }
    return character < 128 && std::isalnum(static_cast<int>(character)) != 0;
}

Console::EscapeAction Console::press_escape() noexcept {
    if (field_open_) {
        field_open_ = false;
        return EscapeAction::ClosedField;
    }
    if (overlay_open_) {
        overlay_open_ = false;
        return EscapeAction::ClosedOverlay;
    }
    return EscapeAction::CloseWindow;
}

void Console::add_text(LineKind kind, const std::string& text) {
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            if (start < text.size()) {
                lines_.push_back({kind, text.substr(start)});
            }
            break;
        }
        lines_.push_back({kind, text.substr(start, end - start)});
        start = end + 1;
    }
    while (lines_.size() > kMaxLines) {
        lines_.pop_front();
    }
    overlay_open_ = true;
    scroll_requested_ = true;
}

void Console::add_lines(const std::vector<ConsoleLine>& lines) {
    for (const ConsoleLine& line : lines) {
        add_text(line.kind, line.text);
    }
}

bool Console::take_scroll_request() noexcept {
    const bool requested = scroll_requested_;
    scroll_requested_ = false;
    return requested;
}

void Console::remember(const std::string& line) {
    browsing_ = false;
    if (line.empty() || (!history_.empty() && history_.back() == line)) {
        return;
    }
    history_.push_back(line);
}

std::string Console::history_up(const std::string& current) {
    if (history_.empty()) {
        return current;
    }
    if (!browsing_) {
        browsing_ = true;
        draft_ = current;
        position_ = history_.size();
    }
    if (position_ > 0) {
        --position_;
    }
    return history_[position_];
}

std::string Console::history_down() {
    if (!browsing_) {
        return {};
    }
    if (position_ + 1 < history_.size()) {
        ++position_;
        return history_[position_];
    }
    browsing_ = false;
    return draft_;
}

}  // namespace ultrasimple::ui
