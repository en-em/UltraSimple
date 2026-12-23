# D33 — Atomic deterministic save

Status: Accepted

## Decision

Saving writes a temporary file and renames it; output is deterministic (2-space indent, sorted keys, trailing newline)

## Rationale

Crash safety and diff-friendly files
