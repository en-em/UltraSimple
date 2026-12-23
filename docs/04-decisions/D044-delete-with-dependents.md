# D44 — Delete with dependents

Status: Accepted

## Decision

`delete X` removes X and everything that cannot exist without it: shapes, submodels and child systems placed in a deleted coordinate system, and anything whose expressions reference a deleted entity, transitively. `edit` lists them and asks; `run` fails unless `force` is given. The root coordinate system cannot be deleted. Implements D4

## Rationale

Never leaves dangling references
