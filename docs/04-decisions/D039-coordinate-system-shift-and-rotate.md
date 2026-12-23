# D39 — Coordinate system shift and rotate

Status: Accepted

## Decision

A coordinate system stores `shift` and `rotate`, three expressions each, default zero. Rotation order is X, then Y, then Z, in degrees, applied after the shift. `identity` means all zeros and cannot be combined with `shift` or `rotate`

## Rationale

Replaces the opaque `transform` string
