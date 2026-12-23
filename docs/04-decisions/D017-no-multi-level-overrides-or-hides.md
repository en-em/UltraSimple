# D17 — No multi-level overrides or hides

Status: Superseded by D55

## Decision

**Superseded by D55.** It said: no multi-level overrides or hides; immediate children only. Lifted on 22 Dec 2026: with overrides evaluated in the container's scope (D54), the precedence question has a simple answer, the outermost override wins (D55)

## Rationale

It removed precedence ambiguity; D55 settles it instead
