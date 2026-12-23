# D37 — Identity form in memory

Status: Accepted

## Decision

In memory, expressions are held in identity form; the command layer converts names to identity form on input and back to names for display (`to_identity_form`, `to_display_form`)

## Rationale

Implements D26
