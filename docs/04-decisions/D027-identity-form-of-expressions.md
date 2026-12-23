# D27 — Identity form of expressions

Status: Accepted

## Decision

Expressions are stored in identity form: `@<uuid>` or `@<uuid>.field`; an identifier without `@` resolves by name

## Rationale

A UUID may start with a digit, so `@` is required; names stay usable for typing and hand-edited files
