# D48 — First attribute commands

Status: Accepted

## Decision

First attribute commands, on shapes only: `attr <shape> <key> = <value>` and `unattr <shape> <key>`. The value is the rest of the line after `=`, trimmed; double quotes keep leading or trailing spaces and allow `\"` and `\\`; `""` is an empty value. A key is not empty and has no whitespace or `=`. Values are never evaluated and renames never change them. `list` prints attributes under their shape, quoted when needed so the text can be typed back. The two-word syntax was replaced by D49 on 10 Dec 2026

## Rationale

Plain text round-trips; free-form values need no escaping in the common case
