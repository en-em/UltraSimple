# D47 — Attribute values are text only

Status: Accepted

## Decision

Attribute values are **text only**. A file that holds a number loads with the number converted to text (its text form as parsed by the JSON library) and a warning; saving always writes text. Booleans, null, arrays and objects are a load error with a path. Opened as undecided and resolved on 9 Dec 2026; supersedes D11. Applies to shape and model attributes (D49)

## Rationale

The user chose text only; one type is simplest to store, edit and show
