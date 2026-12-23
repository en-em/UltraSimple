# D32 — Load policy

Status: Accepted

## Decision

Loading: structural errors are fatal and carry a path such as `shapes[2].dimensions`; entity-level problems skip that entity with a warning; callers must show the warnings before offering to overwrite the file

## Rationale

Hand-edited files load; no silent data loss
