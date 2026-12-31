# Homonym Type Identity Reproducer

Two modules export the same type name; the compiler must not collapse their
identities. Both `liba.zithm` and `libb.zithm` declare `pub struct S`, `pub
trait Conv`, and `implement S as Conv { fn go<U>(self, v: U): i32 }`, returning
`11` and `22`.

Run from the repository root:

```sh
./build/zithc run docs/research/reproducers/homonym-type-identity/main.zithm
./build/zithc run docs/research/reproducers/homonym-type-identity/canon.zithm
./build/zithc build --emit-ir docs/research/reproducers/homonym-type-identity/main.zithm
```

Resolved behavior on Linux x86-64:

- `main.zithm` exits **33**: each call site resolves to its own module's
  implementation.
- `canon.zithm` exits **0**: `@canonicalType(liba.S)` differs from
  `@canonicalType(libb.S)`.

The fix keeps names module-qualified and never collapses them: the HIR type
registry is keyed by (defining module, name) in addition to the bare name, and
the enum and union declaration arms stamp the defining module on the fresh id
the way the struct arm already did. Before the fix `main.zithm` exited **22**
(both call sites emitted `liba.S.Conv.go(U)@…`) and `canon.zithm` exited **1**
(canonical ids equal), reproduced on the main checkout binary (revision
`16557267`).

See [`docs/research/local-issues/homonym-type-identity.md`](../../local-issues/homonym-type-identity.md).
