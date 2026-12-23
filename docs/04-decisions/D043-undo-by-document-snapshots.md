# D43 — Undo by document snapshots

Status: Accepted

## Decision

Undo and redo restore whole-document snapshots (`snapshot()` / `build_document()`); a command that fails, or leaves a model that does not evaluate, is rolled back the same way. `use` is not part of the history. This replaces the Command-pattern wording of §9 and refines D8

## Rationale

Documents are small (about 100 shapes); one mechanism covers every edit, including cascading deletes
