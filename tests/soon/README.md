# `soon/` module test corpus

One directory per `soon/` module directly under this file. `tests/soon/string/`
holds the conformance tests for the frozen `soon/string` surface
(`docs/plans/stdlib/soon-string.md`, ADR 0068), one `#[test]` per promise id.

`zithc` derives the reported test name from the path under `test_dir`, so
`tests/soon/string/accessors.zithm` reports as `string::accessors::<name>`.

Run it directly:

```sh
./build/zithc --include stdlib test tests/soon
```

The allocator, raw-memory, and allocator-backed collection tests are native-only
for now. ADR 0076 makes no VM v2 support promise for them; dynamic allocator
calls and the raw-memory source path are not yet supported by that backend. The
registered harness runs the full corpus natively and stages a separate VM
corpus without `tests/soon/memory/` or `tests/soon/collections/`. Those
exclusions are explicit and do not reduce native coverage.

Run both supported backends through the registered harness:

```sh
./build/test-soon-modules
```

## Open compiler defect: path-dependent `E2007` on `struct -> dyn Trait`

The corpus triggers a real, deterministic frontend defect that depends only on
the **absolute path** of the staged corpus, not on its contents. The same
byte-identical sources fail with:

```
error[E2007]: method call argument type mismatch: expected 'dyn Allocator', has type 'Track'
```

for some staging paths and pass for others.

Minimal reproduction (a local `struct` implementing a stdlib trait, then passed
to a stdlib function taking `dyn Trait`):

```zith
from std/test
from soon/string
from soon/memory/allocators/allocator

struct Track { n: *u64 }

implement Track as Allocator {
    fn alloc(self, size: u64, align: u64): ?raw opaque { return aligned_alloc(align, size) as ?raw opaque; }
    fn free(self, mem: raw opaque, size: u64, align: u64): void { free(mem); }
    fn realloc(self, o: raw opaque, os: u64, oa: u64, ns: u64, na: u64): ?raw opaque { return null; }
}

#[test]
fn m() {
    let mem = malloc(8u64);
    var p: *u64 = mem as *u64;
    (*p) = 0u64;
    let t = Track { n: p };
    var s = must string.init(t, "hi");
    @assert(s.len() == 2u64);
    s.destroy();
}
```

Observed trigger rule (single-level directory directly under
`/home/diogo/Zith--/`, freshly cleared caches, `--no-cache`, one run each):

| path                            | result     |
| ------------------------------- | ---------- |
| `/home/diogo/Zith--/a`          | 1 failed   |
| `/home/diogo/Zith--/b` … `/home/diogo/Zith--/s` | 1 failed |
| `/home/diogo/Zith--/t` … `/home/diogo/Zith--/z` | 0 failed |
| `/home/diogo/Zith--/x/a`        | 0 failed   |
| `/tmp/...`, `/var/tmp/...`, `/home/diogo/probe_*` | 0 failed |
| `/home/diogo/Zith--/abcdefghij` | 1 failed   |

Notes:

- Deterministic: 10/10 identical outcomes per path.
- Independent of the corpus contents: a single reduced file reproduces it.
- Independent of the `soon/string` tests as such: the reduced file above is
  enough.
- **Pre-existing:** a clean `HEAD` (`baf646ff`) build in an isolated worktree
  reproduces the same path sensitivity, so it is not introduced by the current
  uncommitted work.
- The failure appears in `check`/sema alone, i.e. it is a semantic
  conformance-lookup problem, not codegen.
- Not yet root-caused. Leading suspects are type identity / intern hashing
  (`src/types/type-intern.cpp`, `src/types/type-canonical.cpp`) or module
  namespace derivation (`src/sema/hir-lower-utils.cpp` `moduleNamespace`) making
  the `Track -> dyn Allocator` conformance registration miss for some canonical
  paths.

The harness stages the corpus into `fs::temp_directory_path()` (the pattern
`test-stdlib-parity` already uses) so it is outside the defect's trigger. This
is a workaround, not a fix; the underlying defect is open.
