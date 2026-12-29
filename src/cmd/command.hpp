#pragma once

#include <array>
#include <optional>
#include <string>
#include <variant>

// Parsed form of one line typed into `ultrasimple edit` or read by `ultrasimple run`.
// Expressions are kept as text; the command layer evaluates them against a document.
namespace ultrasimple::cmd {

// Three expressions, for example size=(w, 2, 3).
using Vec3 = std::array<std::string, 3>;

// param [name] = expression
struct ParamCommand {
    std::optional<std::string> name;
    std::string expression;
    bool operator==(const ParamCommand&) const = default;
};

// box [name] [size=(w, h, d)] [position=(x, y, z)] [in=coordinate_system]
//     [color=#rrggbb] [opacity=0..1]
struct BoxCommand {
    std::optional<std::string> name;
    std::optional<Vec3> size;
    std::optional<Vec3> position;
    std::optional<std::string> in;
    std::optional<std::string> color;  // "#rrggbb", lower case
    std::optional<double> opacity;     // 0 (invisible) to 1 (opaque)
    bool operator==(const BoxCommand&) const = default;
};

// cs [name] [parent=cs] [identity | shift=(x, y, z) rotate=(rx, ry, rz)]
struct CoordinateSystemCommand {
    std::optional<std::string> name;
    std::optional<std::string> parent;
    bool identity{false};
    std::optional<Vec3> shift;
    std::optional<Vec3> rotate;
    bool operator==(const CoordinateSystemCommand&) const = default;
};

// sub name [path] [in=coordinate_system]
// `path` is the text as typed (a quoted path is unquoted); when it is absent the
// path is "<name>.usm". It is relative to the folder of the model's file.
struct SubCommand {
    std::string name;
    std::optional<std::string> path;
    std::optional<std::string> in;
    bool operator==(const SubCommand&) const = default;
};

// set target = expression      (target: name or name.field)
// set target = (e1, e2, e3)    (for vector fields such as position, size, shift, rotate)
struct SetCommand {
    std::string target;
    std::variant<std::string, Vec3> value;
    bool operator==(const SetCommand&) const = default;
};

// attr key = value             (an attribute of the model; shape is empty)
// attr shape.key = value       (an attribute of a shape)
// The value is plain text, never an expression. It is the rest of the line after '=',
// trimmed; double quotes (with backslash escapes for a quote and a backslash) keep
// leading and trailing spaces.
struct AttrCommand {
    std::optional<std::string> shape;
    std::string key;
    std::string value;
    bool operator==(const AttrCommand&) const = default;
};

// unattr key | unattr shape.key
struct UnattrCommand {
    std::optional<std::string> shape;
    std::string key;
    bool operator==(const UnattrCommand&) const = default;
};

// set! path = expression
// Overrides a parameter or a shape dimension of a child, at any depth (D53,
// D55). The path starts with a submodel of this model: set! leg.foot.width = 0.3.
// The value is an expression in this model's scope.
struct OverrideCommand {
    std::string target;
    std::string expression;
    bool operator==(const OverrideCommand&) const = default;
};

// unset! path
// Removes the override of that path.
struct UnsetCommand {
    std::string target;
    bool operator==(const UnsetCommand&) const = default;
};

// hide path
// Hides a shape of a child, at any depth. Purely visual.
struct HideCommand {
    std::string target;
    bool operator==(const HideCommand&) const = default;
};

// show path
// Shows a shape that was hidden.
struct ShowCommand {
    std::string target;
    bool operator==(const ShowCommand&) const = default;
};

struct RenameCommand {
    std::string from;
    std::string to;
    bool operator==(const RenameCommand&) const = default;
};

struct DeleteCommand {
    std::string name;
    bool force{false};
    bool operator==(const DeleteCommand&) const = default;
};

struct MoveCommand {
    std::string shape;
    std::string coordinate_system;
    bool operator==(const MoveCommand&) const = default;
};

struct UseCommand {
    std::string coordinate_system;
    bool operator==(const UseCommand&) const = default;
};

// edit [path]
// Makes the submodel at the end of `path` the active model: the one that the
// other commands act on (D57). The path is a chain of submodel names, resolved
// from the viewed model: edit foo, edit mid.inner. With no path the viewed model
// becomes active again.
struct EditCommand {
    std::optional<std::string> path;
    bool operator==(const EditCommand&) const = default;
};

// open name_or_path
// Asks for another window on a model (D57, #83). `what` is a submodel name or a
// chain of them, resolved from the viewed model: open leg, open leg.foot. Only
// if it does not begin with a submodel name is it taken as the path of a model
// file, as typed (a quoted path is unquoted): open other.usm. The session checks
// it and reports the request; a window front end opens the window.
struct OpenCommand {
    std::string what;
    bool operator==(const OpenCommand&) const = default;
};

// pin name [min=number] [max=number] [step=number] [slider|field|both]
// Pins a parameter of the active model to the editing bar (#84, D58). Pinning a
// parameter that is pinned already replaces its options: what is not given goes
// back to its default (both widgets, and the range and step that the bar chooses).
struct PinCommand {
    std::string name;
    std::optional<std::string> widget;  // "slider", "field" or "both"
    std::optional<double> min;
    std::optional<double> max;
    std::optional<double> step;
    bool operator==(const PinCommand&) const = default;
};

// unpin name
// Removes the pin of a parameter of the active model.
struct UnpinCommand {
    std::string name;
    bool operator==(const UnpinCommand&) const = default;
};

struct ListCommand {
    bool operator==(const ListCommand&) const = default;
};
struct UndoCommand {
    bool operator==(const UndoCommand&) const = default;
};
struct RedoCommand {
    bool operator==(const RedoCommand&) const = default;
};
struct SaveCommand {
    bool operator==(const SaveCommand&) const = default;
};
struct QuitCommand {
    bool operator==(const QuitCommand&) const = default;
};
struct HelpCommand {
    bool operator==(const HelpCommand&) const = default;
};

using Command =
    std::variant<ParamCommand, BoxCommand, CoordinateSystemCommand, SubCommand, SetCommand,
                 AttrCommand, UnattrCommand, RenameCommand, DeleteCommand, MoveCommand,
                 UseCommand, ListCommand, UndoCommand, RedoCommand, SaveCommand, QuitCommand,
                 HelpCommand, OverrideCommand, UnsetCommand, HideCommand, ShowCommand,
                 EditCommand, OpenCommand, PinCommand, UnpinCommand>;

}  // namespace ultrasimple::cmd
