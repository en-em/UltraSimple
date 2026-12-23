# D42 — edit and run

Status: Accepted

## Decision

`edit` is interactive; `run <model> <script>` is not and never prompts. `run` stops at the first error, reports `script:line`, and exits with status 4. Nothing is saved without `save`. No terminal detection

## Rationale

Predictable automation
