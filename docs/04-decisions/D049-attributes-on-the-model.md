# D49 — Attributes on the model

Status: Accepted

## Decision

The model itself carries attributes too. `attr key = value` and `unattr key` act on the model; `attr shape.key = value` and `unattr shape.key` act on a shape, replacing the two-word form of D48 (the old form is rejected with a hint). The shape is the part before the first dot, so a shape's key may contain dots; a model key cannot. A model attribute may share its name with an entity. In the file the model's attributes are a top-level `attributes` object with the rules of D47; a number there loads with the warning `model: attribute 'k' was a number; it is now text`. `list` shows an `Attributes:` section after the shapes when the model has any. Submodels get the same commands with milestone 7

## Rationale

Uniform syntax for every holder of attributes; dots are free in shape keys but must stay unambiguous for the model
