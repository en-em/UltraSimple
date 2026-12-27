# D40 — Text command language

Status: Accepted

## Decision

Text command language of §9.1: `param`, `box`, `cs`, `set`, `rename`, `delete`, `move`, `use`, `list`, `undo`, `redo`, `save`, `quit`, `help` (`attr` and `unattr` were added by D48 and D49, `sub` by D50, `set` on a name inside a submodel by D56, and `set!`, `unset!`, `hide` and `show` by D53 and D55, built in PR 80). Names are optional on creation; `param` always needs `=`; blank lines and lines starting with `//` are ignored. `set!` and `unset!` are read as verbs that end in an exclamation mark

## Rationale

Resolves §16 items 1, 3 and 4
