# D40 — Text command language

Status: Accepted

## Decision

Text command language of §9.1: `param`, `box`, `cs`, `set`, `rename`, `delete`, `move`, `use`, `list`, `undo`, `redo`, `save`, `quit`, `help` (`attr` and `unattr` were added by D48 and D49, `sub` by D50; `set!`, `unset!`, `hide` and `show` are designed in D53 and D55, and `set` on a name inside a submodel in D56). Names are optional on creation; `param` always needs `=`; blank lines and lines starting with `//` are ignored

## Rationale

Resolves §16 items 1, 3 and 4
