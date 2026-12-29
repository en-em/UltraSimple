#pragma once

#include <optional>
#include <string>

#include "core/uuid.hpp"

namespace ultrasimple::core {

// How the editing bar shows a pinned parameter (#84, D58).
enum class ControlWidget { Slider, Field, Both };

// A parameter pinned to the editing bar. The entry is keyed by the id of the
// parameter, so a rename of the parameter changes nothing stored here. `name` is
// only a label for messages and for a hand-edited file: the document keeps the
// label that was last saved, and a save writes the parameter's current name when
// the parameter exists. `min`, `max` and `step` are optional; the bar chooses a
// default range when they are missing.
struct Control {
    Uuid parameter;
    std::string name;
    ControlWidget widget{ControlWidget::Both};
    std::optional<double> min;
    std::optional<double> max;
    std::optional<double> step;

    bool operator==(const Control&) const = default;
};

}  // namespace ultrasimple::core
