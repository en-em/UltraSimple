#include <exception>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "cmd/edit_support.hpp"
#include "cmd/session.hpp"
#include "core/control.hpp"

// The 'pin' and 'unpin' commands (#84, D58). They act on the active model and are
// undoable like any edit: the pins are part of the document snapshot.
namespace ultrasimple::cmd {
namespace {

std::string number_text(double value) {
    std::ostringstream stream;
    stream << std::setprecision(12) << value;
    return stream.str();
}

// "slider, min=0, max=10, step=0.5"
std::string describe(const core::Control& control) {
    std::vector<std::string> parts{io::widget_name(control.widget)};
    if (control.min.has_value()) {
        parts.push_back("min=" + number_text(*control.min));
    }
    if (control.max.has_value()) {
        parts.push_back("max=" + number_text(*control.max));
    }
    if (control.step.has_value()) {
        parts.push_back("step=" + number_text(*control.step));
    }
    return joined(parts, ", ");
}

}  // namespace

Outcome Session::run(const PinCommand& command) {
    return edit([&]() {
        const core::Uuid id = document_->resolve_or_throw(command.name);
        if (document_->parameter(id) == nullptr) {
            throw EditError("'" + command.name + "' is a " + kind_label(*document_, id) +
                            ", not a parameter");
        }
        if (command.min.has_value() && command.max.has_value() && *command.min > *command.max) {
            throw EditError("min is above max");
        }
        if (command.step.has_value() && !(*command.step > 0.0)) {
            throw EditError("step must be above 0");
        }

        core::Control control;
        control.parameter = id;
        control.name = command.name;
        control.widget = io::widget_from_name(command.widget.value_or("both"))
                             .value_or(core::ControlWidget::Both);
        control.min = command.min;
        control.max = command.max;
        control.step = command.step;

        const bool was_pinned = document_->find_control(id) != nullptr;
        const std::string options = describe(control);
        document_->set_control(std::move(control));
        return (was_pinned ? "Changed the pin of " : "Pinned ") + command.name + " (" + options +
               ")";
    });
}

Outcome Session::run(const UnpinCommand& command) {
    return edit([&]() {
        const core::Uuid id = document_->resolve_or_throw(command.name);
        if (!document_->remove_control(id)) {
            throw EditError("'" + command.name + "' is not pinned");
        }
        return "Unpinned " + command.name;
    });
}

}  // namespace ultrasimple::cmd
