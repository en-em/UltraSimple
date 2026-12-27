# 4. Decision log

One file per decision. Do not delete resolved decisions; add a new file and, if one replaces another, set the status of the old one to "Superseded by Dn".

| # | Decision | Status |
|---|----------|--------|
| [D1](D001-expression-language-scope.md) | Expression language scope | Accepted |
| [D2](D002-scalars-only.md) | Scalars only | Accepted |
| [D3](D003-cycle-detection-required.md) | Cycle detection required | Accepted |
| [D4](D004-transitive-dependent-deletion.md) | Transitive dependent deletion | Accepted |
| [D5](D005-only-pure-number-values-are-overridable.md) | Only pure-number values are overridable | Accepted |
| [D6](D006-relative-paths-for-submodels.md) | Relative paths for submodels | Accepted |
| [D7](D007-evaluate-on-load-and-on-change.md) | Evaluate on load and on change | Accepted |
| [D8](D008-undo-and-redo-per-document.md) | Undo and redo per document | Accepted |
| [D9](D009-metres-degrees-right-handed-z-up.md) | Metres, degrees, right-handed, Z-up | Accepted |
| [D10](D010-free-form-command-language.md) | Free-form command language | Accepted |
| [D11](D011-attributes-string-or-number.md) | Attributes: string or number | Superseded by D47 |
| [D12](D012-target-about-100-primitives.md) | Target about 100 primitives | Accepted |
| [D13](D013-no-heavyweight-gui-toolkit.md) | No heavyweight GUI toolkit | Accepted |
| [D14](D014-container-stores-regenerated-geometry-only.md) | Container stores regenerated geometry only | Accepted |
| [D15](D015-disk-changes-prompt-reload.md) | Disk changes prompt reload | Accepted |
| [D16](D016-single-project-md-as-session-handoff.md) | Single PROJECT.md as session handoff | Accepted |
| [D17](D017-no-multi-level-overrides-or-hides.md) | No multi-level overrides or hides | Superseded by D55 |
| [D18](D018-cross-model-cycles-detected.md) | Cross-model cycles detected | Accepted |
| [D19](D019-stale-overrides-flagged-and-prompted.md) | Stale overrides flagged and prompted | Accepted |
| [D20](D020-gui-toolkit-dear-imgui-and-glfw.md) | GUI toolkit: Dear ImGui and GLFW | Accepted |
| [D21](D021-build-cmake-vcpkg-github-actions.md) | Build: CMake, vcpkg, GitHub Actions | Accepted |
| [D22](D022-guids-for-referenceable-entities.md) | GUIDs for referenceable entities | Accepted |
| [D23](D023-guids-of-deleted-entities-retained.md) | GUIDs of deleted entities retained | Accepted |
| [D24](D024-application-name-ultrasimple.md) | Application name: UltraSimple | Accepted |
| [D25](D025-ids-are-uuidv4-in-hex.md) | Ids are UUIDv4 in hex | Accepted |
| [D26](D026-references-use-uuids.md) | References use UUIDs | Accepted |
| [D27](D027-identity-form-of-expressions.md) | Identity form of expressions | Accepted |
| [D28](D028-duplicate-names.md) | Duplicate names | Accepted |
| [D29](D029-names-of-deleted-entities.md) | Names of deleted entities | Accepted |
| [D30](D030-one-dependency-graph-per-model.md) | One dependency graph per model | Superseded by D54 |
| [D31](D031-file-format-usm-json-version-1.md) | File format: .usm JSON version 1 | Accepted |
| [D32](D032-load-policy.md) | Load policy | Accepted |
| [D33](D033-atomic-deterministic-save.md) | Atomic deterministic save | Accepted |
| [D34](D034-evaluation-all-or-nothing.md) | Evaluation all-or-nothing | Accepted |
| [D35](D035-roadmap-order.md) | Roadmap order | Accepted |
| [D36](D036-command-line-tool.md) | Command-line tool | Accepted |
| [D37](D037-identity-form-in-memory.md) | Identity form in memory | Accepted |
| [D38](D038-cuboid-renamed-box.md) | cuboid renamed box | Accepted |
| [D39](D039-coordinate-system-shift-and-rotate.md) | Coordinate system shift and rotate | Accepted |
| [D40](D040-text-command-language.md) | Text command language | Accepted |
| [D41](D041-automatic-names-and-config-prefixes.md) | Automatic names and config prefixes | Accepted |
| [D42](D042-edit-and-run.md) | edit and run | Accepted |
| [D43](D043-undo-by-document-snapshots.md) | Undo by document snapshots | Accepted |
| [D44](D044-delete-with-dependents.md) | Delete with dependents | Accepted |
| [D45](D045-move-changes-only-the-coordinate-system.md) | move changes only the coordinate system | Accepted |
| [D46](D046-color-and-opacity.md) | Color and opacity | Accepted |
| [D47](D047-attribute-values-are-text-only.md) | Attribute values are text only | Accepted |
| [D48](D048-first-attribute-commands.md) | First attribute commands | Accepted |
| [D49](D049-attributes-on-the-model.md) | Attributes on the model | Accepted |
| [D50](D050-the-sub-command-and-path-base.md) | The sub command and path base | Accepted |
| [D51](D051-unresolved-submodels.md) | Unresolved submodels | Accepted |
| [D52](D052-nested-references.md) | Nested references | Accepted |
| [D53](D053-overrides-and-hides.md) | Overrides and hides | Accepted; built (storage PR 71, evaluation PR 76, commands PR 80) |
| [D54](D054-evaluation-across-models.md) | Evaluation across models | Accepted; built (PR 65 for reads, PR 76 for overrides) |
| [D55](D055-overrides-and-hides-at-any-depth.md) | Overrides and hides at any depth | Accepted; built (storage PR 71, evaluation PR 76, commands PR 80) |
| [D56](D056-set-resolves-names-in-the-target-model.md) | set resolves names in the target model | Accepted; built (PR 78, PR 79, the `set!` hint in PR 80) |
| [D57](D057-several-models-active-model-and-windows.md) | Several models: the active model and separate windows | Accepted; not built (#82, #83) |
| [D58](D058-editing-bar-pinned-parameters-and-selection.md) | Editing bar, pinned parameters and selection | Accepted; not built (#84, #85) |
