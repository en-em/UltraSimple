## 2. Project overview

UltraSimple (formerly "ME") is a simple, parametric, hierarchical, interactive 3D model
editor written in C++. It supports simple solid primitives and their placement relative
to coordinate systems. There is no CSG: shapes may intersect but are never merged into
new solids.

Design pillars:

- **Simple** — a small set of primitives, no boolean geometry.
- **Parametric** — dimensions and transforms are symbolic expressions over named parameters.
- **Hierarchical** — models embed other models by reference, with local overrides.
- **Interactive** — live graphical feedback, text commands, and on-screen editing.
