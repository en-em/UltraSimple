# D28 — Duplicate names

Status: Accepted

## Decision

The UI disallows duplicate names; hand-edited files with duplicates load with a warning, and an ambiguous name in an expression is an error asking the user to rename one entity

## Rationale

Hand edits must never crash the loader
