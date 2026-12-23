# D5 — Only pure-number values are overridable

Status: Accepted

## Decision

Only pure-number values are overridable: a parameter or, from D55, a shape dimension, whose expression in the file that defines it has no references. So `3`, `-3`, `2*3` and `sqrt(4)` qualify, and `w`, `w * 2` and `leg.width` do not. The override value is an expression (D53). Kept unchanged on 22 Dec 2026 when overrides were extended to any depth

## Rationale

Avoids most override conflicts
