## 18. Controls and the editing bar (#84, D58)

A parameter can be **pinned**: the model then says that it is one the user wants to change
often, and the window shows it in the editing bar with a slider, a field, or both. This section
extends the file format (section 8) and the command language (section 9).

### 18.1 File format

The model has a sixth array, `controls`, that follows `submodels`:

```json
"controls": [
  {"id": "<parameter uuid>", "name": "w", "widget": "slider",
   "min": 0, "max": 10, "step": 0.5}
]
```

- One entry per pinned parameter. `id` is the id of the parameter and the only required
  field. `name` is a label; saving writes the current name of the parameter, so a rename shows
  in the file. `widget` is `slider`, `field` or `both` and defaults to `both`. `min`, `max` and
  `step` are optional numbers and are left out when not set.
- The array may be absent and then counts as empty. Saving always writes it, also when empty.
- Pins are part of the snapshot of the model, so `undo`, `redo` and the unsaved-changes check
  cover them.

Load policy, in the terms of section 8.2:

| Problem | Result |
|---------|--------|
| An unknown `widget`, `min` above `max`, `step` not above 0, a `min`, `max` or `step` that is not a number, a missing `id`, a malformed id | Load fails; the error carries the path, for example `controls[0].widget` |
| The same parameter pinned twice | The first entry is kept; the other is skipped with a warning |
| A pin whose parameter does not exist | Loads; the entry is kept, saved unchanged and not shown in the bar, with a warning |

### 18.2 Commands

```
pin <name> [slider | field | both] [min=<n>] [max=<n>] [step=<n>]
unpin <name>
```

- `pin` acts on the active model (the one `edit` chose). The options may come in any order and
  the numbers may be negative. Pinning a parameter that is pinned already replaces its pin:
  the answer is `Pinned w (slider, min=0, max=10, step=0.5)` the first time and `Changed the
  pin of w (...)` after that.
- Errors, each changing nothing: the name is not a parameter (`'box1' is a shape, not a
  parameter`), `min is above max`, `step must be above 0`.
- `unpin` removes the pin; a name that is not pinned is an error (`'w' is not pinned`).
- Both are one undo step each.

### 18.3 Gestures

A slider drag runs many `set` commands. They are run under one **gesture**: the workspace
hands out ids that are never 0 and never repeat, also across windows, and the steps that are
recorded under the same id merge into one undo step, so one `undo` goes back to before the
first. Any command recorded without that id, and any `undo` or `redo`, ends the merge. A
command that fails is not recorded and does not end it. In code: `Session::begin_gesture()`,
`Session::execute(command, gesture)` and `execute_line(line, gesture)`.

### 18.4 The editing bar

The window shows a panel at the top right, titled `Parameters - <file>`. Every window has its
own.

- **What it shows.** The pinned parameters of the **active** model, so `edit baz` moves the bar
  to the pins of `baz.usm` and `edit` brings back those of the viewed model. A slider or field
  changes the model that is being edited, like a `set` typed in the command field. The values are
  those of that model on its own.
- **Rows.** The name, then a slider and/or a field as the pin says. The field takes a number or
  an expression; Enter or leaving the field accepts it, Escape gives up. A refusal shows in red
  under the row and keeps the text.
- **Derived parameters.** A parameter whose expression is not a plain number (it reads other
  parameters, or is a formula such as `w * 3`) has a **field only**, whatever its pin says. A
  slider would replace the formula with a number. Typing a value in the field still replaces
  it, on purpose, and `undo` brings it back.
- **Slider range.** `min` and `max` of the pin, when both are given. A missing end comes from
  the default range: 0 to twice the value, twice a negative value to 0, and 0 to 1 for a value
  of 0. It is chosen once for a parameter and kept while the value moves, so the slider does not
  run away under the mouse; it grows when the value leaves it. With a `step`, the value goes to
  the nearest step.
- **Menu.** Right-click a name: Slider only, Field only, Slider and field, Unpin. These run
  `pin` and `unpin` lines, which are echoed in the output window and keep the range and step
  of the pin.
- **`+`.** Lists the parameters that are not pinned; choosing one runs `pin <name>`.
- **Keyboard.** While a field of the bar has the keyboard, typing does not open the command
  field and Escape does not close the window.

The logic of the bar, without drawing, is `ui::ControlBar` (`ui/control_bar.hpp`); the editor
that connects it to a session is `app::SessionEditor` (`bar()`, `bar_version()`,
`set_parameter()`).
