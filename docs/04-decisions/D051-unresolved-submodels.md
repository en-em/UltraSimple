# D51 — Unresolved submodels

Status: Accepted

## Decision

A submodel whose file is missing, unreadable, invalid or cyclic is kept as **unresolved**: it stays in the container with its name, path and coordinate system, it is saved unchanged, and loading prints a warning that names the path and the reason. It contributes no geometry and cannot be overridden or referred to until it resolves. The `sub` command itself still fails if the file cannot be loaded and evaluated. The reload prompt (D15) is the way to resolve it. Decided 10 Dec 2026; refines D32 for submodels; built in PR 31. Include cycles are found by file identity, not by path text (§9.3)

## Rationale

Saving a container must never lose an instance because a file was moved
