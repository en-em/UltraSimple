# D41 — Automatic names and config prefixes

Status: Accepted

## Decision

Automatic names are `<prefix><lowest free number>`; the prefixes (`box`, `CS`, `param` by default) come from a per-user `config.json`, overridable with `--config <file>`; an invalid prefix is ignored with a warning

## Rationale

Full-word defaults; users can pick their own
