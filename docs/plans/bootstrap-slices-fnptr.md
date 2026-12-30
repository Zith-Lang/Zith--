# Function values and C-runtime slices

> Status: implemented in Zith--. This bootstrap work is complete and kept here
> as a maintenance note; it is not an active Zith-- plan. Tests and docs
> already cover the shipped function-pointer and runtime-slice behavior.

## Summary

This bootstrap step makes `fn(params): R` usable as a first-class value type and
keeps the existing C ABI representation for mutable slices. It does not add
closures, generic function-pointer types, or automatic slice memory management.

## Frontend

`fn(i32): i32` is parsed as a `TypeExprKind::Function` node. Its
`arguments` vector stores each parameter first and the return type last, which
matches the existing sema function lowering and compact type encoding. A return
type is required after `:`; `->` in a type value is not accepted. The formatter
and C API render the same `fn(params): R` spelling.

## Sema and HIR

Normal and `extern fn` declarations already lower to `FunctionType`, so
`var f: fn(i32): i32 = double;` and `apply(f, 7)` pass semantic analysis once
the parser accepts function types. HIR lowering tags indirect calls with a
lowered `HirCall::fn_type`, while direct calls keep `callee = kInvalidHirExpr`
and a resolved symbol.

## Codegen

LLVM lowers `TypeFn` values to pointer type, matching the C function-pointer
ABI. The call emitter reconstructs a concrete `llvm::FunctionType` from
`HirCall::fn_type` for indirect calls and invokes the callee value through it.
Direct calls continue to resolve through the HIR symbol table.

## Cache and verification

`CompactExprKind::Call` serializes `fn_type` in `ref_e`, alongside the existing
`callee` and `resolved_fn` fields. Tests cover parsing, sema acceptance and
type-mismatch rejection, HIR shape, function-pointer codegen against a C
runtime, mutable slice reads/writes against a C runtime, and cache/ZIRL
round-trips for function and slice compact types.

## Example artifacts

No example program was shipped for this step. The codegen test in
`tests/test-codegen.cpp` (the function-pointer case builds a C runtime that
receives a function value from Zith) links the C runtime directly, because the
automated example suite only runs self-contained `.zithm` programs. Cold and
warm cache paths are covered separately in `tests/test-cache.cpp`.
