# Imported Enum Value Hang Reproducer

Reading an enum variant through an imported module into an unannotated local
hangs codegen. `lib.zithm` declares `pub enum Color { Red = 0, Green = 1 }`.

Run from the repository root (`timeout` is required: the defect is a hang):

```sh
timeout 10 ./build/zithc build --emit-ir docs/research/reproducers/imported-enum-value-hang/e_let.zithm
```

| Probe | Source | Current result |
| --- | --- | --- |
| `e_let.zithm` | `let c = lib.Color.Red;` | hangs (exit 124, ~99% CPU) |
| `e_annot.zithm` | `let c: lib.Color = lib.Color.Red;` | exit 0 |
| `e_discard.zithm` | `_ = lib.Color.Red;` | exit 0 |

`zithc check e_let.zithm` passes; `build`, `build --emit-ir`, and `run` all
hang. A `Color` declared in the same module as `main` does not hang. Reproduced
on the main checkout binary (revision `16557267`).

Expected: `e_let.zithm` terminates like the annotated form (or fails with a
diagnostic), instead of spinning forever.

See [`docs/research/local-issues/imported-enum-value-hang.md`](../../local-issues/imported-enum-value-hang.md).
