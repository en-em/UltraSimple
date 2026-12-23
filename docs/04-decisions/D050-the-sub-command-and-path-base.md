# D50 — The sub command and path base

Status: Accepted

## Decision

Adding a submodel: `sub <name> [<path>] [in=<cs>]` (section 9.3). The name is required and must be unique. If the path is omitted it is `<name>.usm`; a path that is given is used exactly as written. **A relative path is resolved against the folder of the container's file, never the current working directory**; the container file is made absolute once when it is opened, so `edit` and `run` agree wherever they are started. The path is stored as written with `\` turned into `/`; absolute paths, drive letters and empty paths are rejected; `..` is allowed. The path may be quoted like an attribute value. The instance sits at the origin of the coordinate system given by `in=` (default: the working one); offsets and rotations come from a coordinate system. Decided 10 Dec 2026; built in PR 29

## Rationale

Folder-portable hierarchies (D6); the same result from any shell folder; one placement mechanism
