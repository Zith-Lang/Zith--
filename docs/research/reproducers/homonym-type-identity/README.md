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

Current (defective) behavior on Linux x86-64, reproduced on the main checkout
binary (revision `16557267`):

- `main.zithm` exits **22** (expected **33**). Both call sites emit the same
  symbol, `liba.S.Conv.go(U)@…`, so `libb`'s value runs `liba`'s implementation.
- `canon.zithm` exits **1** (`@canonicalType(liba.S)` equals
  `@canonicalType(libb.S)`).

Expected: the two `S` types have distinct canonical ids (they differ in
defining module) and each call site resolves to its own implementation, so
`main.zithm` exits **33** and `canon.zithm` exits **0**. If the intended rule is
to refuse a same-named type from two modules, both probes should fail with a
diagnostic instead of silently collapsing.

See [`docs/research/local-issues/homonym-type-identity.md`](../../local-issues/homonym-type-identity.md).
