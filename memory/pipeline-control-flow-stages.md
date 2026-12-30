# Pipeline Control-Flow Stages

The control-flow stage contract lives in `docs/specs/pipeline-control-flow-stages.md`
and ADR-0070. `PerModuleSema::inferPipe` already binds the stage expression to
`stage` before checking its kind. Do not redeclare `stage` in a later
`PipeDo`-specific branch because the project's `-Wshadow` build treats that as
a failure. In HIR lowering, use a distinct name such as `effective_stage` for
the fallback stage node.

At the 2026-12-13 checkout, `test-codegen` also reports two unrelated failures
because `stdlib/soon/collections/hash_map` and `dyn_array` are absent (the files are now `hash-map.zithm` and `dyn-array.zithm`). The
pipeline-control runtime test itself passes in that executable.
