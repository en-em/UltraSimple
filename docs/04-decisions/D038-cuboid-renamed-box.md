# D38 — cuboid renamed box

Status: Accepted

## Decision

The primitive `cuboid` is renamed `box`; the file value is `"box"`. File format version stays 1 and is changed in place until the first deployment; files with `"cuboid"` or the old `transform` field no longer load

## Rationale

Shorter name; no users yet, so no migration
