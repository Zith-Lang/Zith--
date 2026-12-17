# HIR Call Target And Receiver Syntax

`methodDeclFromTarget` returns the declaration for any resolved function, including free generic calls with an explicit leading `self` parameter. Its result alone does not mean the source call has an implicit receiver. `HirLowerModern::lowerCall` adds a receiver argument only when the callee is a `Field` or `Arrow` expression with a receiver operand, the resolved declaration has an owner, and its first parameter is `self`.

For a nominal trait requirement called through a field of a bounded generic
parameter, resolve the receiver owner after `substituteCurrentInstance` and
strip qualifiers before classifying its type. Pointer receivers must count as
concrete owners too. Otherwise a generic instantiation can emit the pointer's
`implement` method but leave the call targeting the abstract trait declaration,
which fails at link time. The compile-link-run regression is
`test_generic_trait_bound_pointer_field_dispatch_runtime` in
`tests/test-codegen.cpp`; the contract is in
`docs/specs/generic-trait-dispatch-for-pointer-arguments.md`.
