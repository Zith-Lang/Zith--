# Register-Interpreter Comparison

`benchmarks/interpreters/` holds two interpreters for the same tiny register
machine (u64 registers, arithmetic ops, one PRINT), one in C++ with `switch`
dispatch (`cpp/interp.cpp`) and one in Zith-- with `state`/`jump` dispatch
(`zith/interp.zithm`), plus `run.py` which builds, validates against an
independent checksum, and times both. `test-interpreters` (CTest) builds the
Zith-- side through the real CLI and checks both agree with the reference.

## Zith-- interpreter gotchas

- Dispatch via `state`/`jump` needs the successor handlers in a module-level
  `const HANDLERS: [N]state(...): R` table; each handler does
  `jump (raw HANDLERS[raw prog[next].op])(...)`. `raw` on the index and on the
  `state` value is required. The C++ side is the same idea as a `switch`.
- Register/slice mutation inside a handler needs the register parameter to be
  `var regs: []u64`; a plain `[]u64` param rejects `regs[i] = ...` with
  `E2010 cannot write through immutable binding`. Reading an element into a
  local then using it in arithmetic also needs `raw regs[i]` to strip the `?T`
  optional that indexing yields.
- Building a `[]T` view of a local array needs `raw arr[0..n]` (a `raw` slice
  expression), not `@ptrOf(arr)` (`E4008` pointer-escape) nor `&arr[0]`
  (`E3001` raw prefix not allowed on `&`). A `[]T` slice parameter is the clean
  way to pass mutable storage into states.
- `zithc fmt` currently corrupts `jump`/`var`-parameter state code (it drops the
  `raw HANDLERS[...]` dispatch and the `var` on the slice param). Do not run the
  formatter on these files; keep them hand-formatted.
- Reading N at runtime: `main(argc: i32, argv: *?*char)` with pointer indexing
  (`argv[1]`, then walking `*char` in a loop) trips an internal compiler error
  `E5001 HIR guarded index lacks its dominating bounds-check edge`. Read runtime
  input from stdin via `getchar()` instead, or use `sscanf` into a `var` (then
  the `&n` move blocks later reads of `n`).

## Building through `zithc` from a test

- `zithc build` resolves the project root by walking up from the CWD for a
  `ZithProject.toml`, stopping only at a `.git` boundary. A CI/scratch build
  tree lives outside the checkout, so the walk escapes the repo and can adopt an
  unrelated manifest above `$HOME` (observed: `/home/diogo/ZithProject.toml`
  missing `version`, giving `invalid package manifest`). The
  `test-interpreters` harness therefore `cd`s to the repo root before invoking
  `zithc`, and passes `--include <stdlib>` explicitly.
- `zithc` writes `cache/`, `.zith-cache/`, and `target/` next to the *source*
  file, so the test stages `interp.zithm` into its build-tree workdir before
  building. Building the checked-in source in place litters the repo.

## Measured behavior (one x86-64 host)

- Small N is process-launch bound: the Zith-- binary links only `libc`, the C++
  binary also loads `libstdc++`/`libm`/`libgcc_s`, so Zith-- looks faster below
  ~10k iterations. Do not read that as dispatch speed.
- Large N is dispatch bound: the two are within noise, Zith-- at ~0.87-0.95x of
  C++ (~1.7-1.9 ns/instruction for both). The C++ loop stays in one frame with a
  compiler jump table; each Zith-- `state` handler ends in `musttail` and indexes
  the single module-level `@HANDLERS` constant via `getelementptr`, so the table
  is not rebuilt per dispatch.
- `N = 0` never terminates in either interpreter (u64 counter underflows), by
  the machine's own wraparound semantics.

## Codegen bugs fixed

An audit of the value codegen (prompted by the dispatch-table bug in A) found
several silent-miscompile / abort patterns in the same area. All are fixed and
covered by `tests/test-codegen.cpp`; the whole suite passes (57/57 ctest).

### A. Dispatch-table address (`emitAddrOf` had no global-const case)

Indexing a top-level `const` aggregate (`raw HANDLERS[op]`) used to lower wrong:
`CodeGenEmit::emitAddrOf` in `src/codegen/codegen-emit-agg.cpp` had no case for
`hir::HirGlobalConstLoad`, so it fell through to the value-spill fallback and
materialized a fresh copy of the whole array on the stack at every use site.
GlobalDCE then dropped the never-addressed `@HANDLERS` global, and each handler
did `alloca [N x ptr]` + N stores per dispatch, making the Zith-- interpreter
1.6x-2.2x slower than C++. The fix returns `module_->getNamedGlobal(name)` for a
`HirGlobalConstLoad` so the index GEPs into the global. This also fixes the
cyclic-table probe (`cyc3`). Regression: `test_const_array_index_addresses_global`.

### B. `&x` re-listed a subset of addressable cases (`emitUnary` Ref)

`emitUnary` in `src/codegen/codegen-emit-expr.cpp` had an early `if (un.op == Ref)`
block covering only var / slot_load / field / index / deref and returning
`nullptr` otherwise, while the switch's `case Ref` was unreachable dead code.
Missing: `ExternalGlobalAddr`, `GlobalConstLoad`, `SlotAddr`, `UnionCast`. Fix:
delegate the early `Ref` to `emitAddrOf(un.operand, mod)`, which is a strict
superset. `&extern_var` now yields `ptr @counter` instead of null. Regression:
`test_address_of_external_global_runtime`.

### C. Aggregate `==`/`!=` compared only field 0 (silent miscompile + abort)

The `?dyn` niche commit added a branch in `emitBinary`: any two equal struct-typed
operands lowered to `CreateExtractValue(..., {0U})`. That broke (1) struct
equality (ignored every field past the first), (2) non-niche optional equality
(ignored the presence tag, so `Some(0) == None` was true), and (3) array equality
(`extractvalue` on an array → invalid LLVM `icmp` → compiler abort, exit 134).
Fix: an anonymous-namespace helper `emitStructuralEquality(builder, lhs, rhs)`
recurses over struct fields and array elements (float → `FCmpOEQ`, int/ptr →
`ICmpEQ`; `nullptr` on unsupported). The branch now fires for
`isStructTy() || isArrayTy()` on Eq/Ne. `?dyn`/`dyn` still works (struct of two
pointers compared field-wise; all-zero == None). Regression:
`test_structural_equality_runtime`.

### D. Ordering comparisons on aggregates aborted codegen

`a < b` on structs/arrays reached LLVM and tripped the `ICmpInst::AssertOK`
assertion. Fix in `inferBinary` in `src/sema/sema-expr.cpp`: an `ordering` guard
(`< > <= >=`) reports `"ordering comparison requires scalar operands; use
==/!= to compare aggregates"` (E3001 TypeMismatch) for a deny-list of
definitely-aggregate kinds (Array, Slice, Struct, Union, Optional, Dyn, Sum,
Pack, Function, Trait). A deny-list, not an allow-list, is required because
`maxOf<T>` in `tests/lang/tests/generics.zithm` orders an uninstantiated type
var. `==`/`!=` stay unrestricted. Regression: `test_aggregate_ordering_is_rejected`.

### E. `?fn` / `?state` optional layout mismatch (ICE, fixed)

`f = TBL[1]` (a `state` value read from a table) is an optional aggregate, and
`dock (raw f)(10)` read its payload. `CodeGenType::lower` for a `TypeOptional`
used `inner->isPointerTy()` to decide the niche, so *any* pointer-shaped inner
collapsed to a bare-pointer representation. `?state`/`?fn` lower to a bare `ptr`
(`TypeFn` -> `ptr`), so codegen produced a `ptr`, but `HirLowerModern::
isNicheOptional` only recognises `?*T` and `?dyn T` and still emitted a field-0
extraction. That became `getelementptr inbounds nuw ptr, ptr %f, i32 0, i32 0`
and failed IR verification ("Invalid indices for GEP pointer type", E5001).

The fix keys the niche on the *kind* (`Ptr` or `Dyn`) instead of
`inner->isPointerTy()`, matching `isNicheOptional` exactly, so `?fn`/`?state`
keep the tagged `{ inner, i1 }` layout and field-0 reads stay on a struct.
Regressions: `test_bound_state_value_dock_runtime`,
`test_optional_function_value_runtime`. (The VM v2 lowerer's own
`isNicheOptional` only lists `Ptr`; it does not model `?dyn` as a niche and was
left as-is.)

### F. Arithmetic on same-typed aggregates aborted codegen

`a + b` (also `- * / %`) where both operands share an aggregate type (struct,
array, slice, optional, dyn, ...) passed sema and reached `add %struct, %struct`,
which failed IR verification with E5001. Fix in `inferBinary` in
`src/sema/sema-expr.cpp`: extract the "definitely aggregate" predicate into a
file-local helper `isDefinitelyAggregate(type_table, type)` and use it in both
the ordering branch (D) and the new arithmetic branch, which reports
`"arithmetic requires scalar operands"` (E3001 TypeMismatch).
Regression: `test_aggregate_arithmetic_is_rejected`.

### G. Indexing a `lend`/`view` parameter returned the borrow, not the element

A `lend`/`view` parameter is an ABI pointer whose pointee is the borrowed value
(`borrowParamType` in `src/sema/sema-type.cpp` wraps it as
`*lend T`/`*view T`). `s[i]`, `s[lo..hi]` and `for (x in s)` on such a parameter
did not read through the borrow, so `fn elem(s: lend []u64): u64 { raw s[0u64] }`
reported `has type '[]u64'` (the slice itself) and for-in failed with
`iterator type '*[]u64' is missing a 'next' method`. `p.field` already
auto-derefs this way; index/slice/for-in did not.

Fix: a parameter-aware helper `PerModuleSema::borrowParamPointee(ExprId)`
(plus `isParameterLocal`) returns the qualifier-stripped pointee only when the
expression is a real borrow parameter, so a plain `*view []char` local produced
by a cast is *not* treated as one (that mistake regressed
`soon/environment.zithm`). Callers: `inferIndex`, `prepareLValueIndexTypes`,
`inferSliceRange`, `inferForIn` in sema, and `lowerIndex`, `lowerSliceRange`,
`lowerForIn` in HIR lowering, each of which now inserts a `Deref` of the borrow
pointer before indexing/iterating. `lowerForIn` scopes the unwrap to the
indexed (array/slice) branch only; the `next` protocol still receives the borrow
pointer as the receiver. Regressions: `test_borrow_slice_parameter_index_runtime`,
`test_pointer_local_is_not_auto_dereferenced_on_index`.

### H. Unrecognized numeric literals typed as `error` and dropped silently

The lexer emits any digit-led run as a single `TokenKind::Literal` token
(`src/frontend/ast-lowerer.cpp`). `PerModuleSema::inferLiteral` only recognized
`null`/bool, the narrow `looksFloat` shape `[sign]digits.digits`, and the integer
forms. Anything else fell through to `return error_type` with no diagnostic, and
codegen's `emitLiteral` returns null for `error`/`invalid`, so the initializer
was dropped and the binding read an uninitialized slot. That silently
miscompiled the documented float forms `1.0f` / `3.14f`
(`docs/06-mutability-bindings.md`, `docs/03-type-system.md`) and every malformed
literal (`1.5x`, `1abc`, `1.5.5`, `0x`), and made `1.5e-3` / `3.14e2` read 0.

Fix: `looksFloat` (`src/sema/sema-modern-utils.cpp`) now accepts the full decimal
grammar (optional fraction, exponent with optional sign, and the `f`/`F`/`f32`/
`f64` suffix), `floatSuffix` pins the width (f32 vs f64) in `inferLiteral`,
`adaptNumericLiteral` and `literalAdaptsTo`, the lexer consumes a signed
exponent (`1.5e-3` was lexed as `1.5e` + `-` + `3`), and the `inferLiteral`
fall-through now reports `E0006 InvalidNumericLiteral`. Regressions:
`test_float_literal_suffix_and_exponent` (codegen),
`test_numeric_literal_suffixes_and_exponents` (sema).

### I. `dyn`/`opaque` payload spill allocated per iteration (stack growth)

`emitMakeDyn`/`emitMakeOpaque` (`src/codegen/codegen-emit-expr.cpp`) spilled the
erased concrete payload with a point-of-use `builder_.CreateAlloca`. The
`HirSlotAlloca` path (slice/primitive payloads) was hoisted to the function
entry block in `17082c72`, but these two spills were left behind, so building a
`dyn` from a temporary inside a loop allocated fresh stack storage every
iteration and walked the stack pointer down until it faulted (a 1M-iteration
`bump(Cat { n: 1 })` loop segfaulted). Fix: both use `emitHoistedAlloca`
(one frame slot per make node, allocated in the entry block; `emitExpr` emits
each HIR node once, so the slot is reused across iterations). Regression:
`test_dyn_payload_spill_does_not_grow_stack`.

### J. Aggregate-address and union-cast spills allocated per iteration

The same defect class hit three more sites: the aggregate-address spill in
`emitAddrOf`/`emitFieldAddr` (`src/codegen/codegen-emit-agg.cpp`, taken when a
field or address is needed from a temporary, e.g. `P { x: 1 }.x`) and the
union-cast storage in both `emitAddrOf` and the `HirUnionCast` case of
`emitExpr`. Addressing a field of a temporary aggregate inside a loop
segfaulted for the same reason. Fix: all four sites use `emitHoistedAlloca`.
Regression: `test_aggregate_address_spill_does_not_grow_stack`.

### K. Out-of-range integer literals aborted the compiler on an `APInt` assertion

`emitLiteral` (`src/codegen/codegen-emit-expr.cpp`) built the constant for an
integer literal with `llvm::APInt(bits, static_cast<uint64_t>(lit.i), is_signed)`
and no `implicitTrunc`. When the literal's mathematical value did not fit the
target width the constructor's `isIntN`/`isUIntN` check asserted and aborted the
compiler (exit 6). Triggers included `var e: i8 = 200`, `var a: u8 = 300`,
`var x: i32 = 5000000000`, `var x: i32 = 0xFFFFFFFF` (an idiomatic hex mask),
and suffixed forms such as `128i8`.

Two-part fix. (1) Codegen hardening: the `APInt` constructor now passes
`/*implicitTrunc=*/true`, so it keeps the low `bits` of the literal as its bit
pattern and can never assert. (2) Sema now rejects the genuinely-invalid
literals up front: a post-inference pass `PerModuleSema::checkIntegerLiteralRanges`
(`src/sema/sema-cast-coerce.cpp`, declared in `sema-modern.hpp`, called from
`checkExpressions` in `sema-modern.cpp`) checks each integer literal against the
type it finally inferred. Decimal literals must fit the target's signed/unsigned
range exactly. Radix-prefixed literals (`0x`/`0b`/`0c`) are treated as
bit-pattern spellings, so they may use the target's full unsigned width: `0xFFFFFFFF`
as i32 is -1, `0xFFFF` as i16 is -1, `0xFF` as u8 is 255. A literal directly under
a unary `-` gets that sign. Literals already covered by the range-bound and
enum-discriminant diagnostics are skipped so nothing is double-reported.
Regressions: `test_integer_literal_out_of_range_is_rejected`,
`test_integer_literal_boundaries_and_bit_patterns`.

### L. A `const` initialized from another `const` crashed codegen (null IRBuilder)

`const B: i32 = A;` (also a chain `const C = B`, a struct/array literal field
such as `const P0: P = P { x: A }`, and `const F2: bool = F`) segfaulted the
compiler. `emitConstGlobals` (`src/codegen/codegen.cpp`) builds each global's
initializer with an `llvm::IRBuilder` that has **no insertion point**, and the
`HirGlobalConstLoad` branch of `emitExpr` (`codegen-emit-expr.cpp`) emitted
`builder_.CreateLoad(...)`, which dereferences the null block via
`getDataLayout()`. A load is also not an `llvm::Constant`, so it could never be
an initializer anyway. Only a *direct* reference crashed; forms that hit a
different emitter (cast, `@sizeOf`, enum value) were already rejected earlier by
the "const initializer must be a constant expression" check.

Fix: `CodeGenEmit::setConstantContext(true)` is set for the const-initializer
pass; the `HirGlobalConstLoad` branch then returns the referenced global's own
`getInitializer()` (a `const` is immutable) instead of loading. References that
appear *before* the referenced const's declaration (`const B = A; const A = 3;`)
still diagnose cleanly (`E5001 const initializer ... is not a constant
expression`) rather than crash, since the referenced global has no initializer
yet. Regression: `test_const_global_referencing_another_const`.

### M. `raw opaque as <one-field struct>` wrapped instead of extracting

`var back: S = raw o as S` (or `o as S`) where `S` is a one-field struct emitted
`insertvalue %S, { ptr, i32 }` and failed IR verification (E5001). In
`HirLowerModern::lowerCast` (`src/sema/hir-lower-expr-value.cpp`) the
"nominal wrapper" cast path (`T as Nominal` for a one-field struct) ran *before*
the `from_opaque` extraction branch, so it wrapped the opaque `{ ptr, u32 }`
value in a one-field `S` literal instead of extracting the erased payload. Fix:
the wrapper path is now guarded with `!from_opaque`, so a bare-opaque source
falls through to the opaque-extraction branch (checked or `raw`). The genuine
nominal wrapper path (`type UserId = i32; n as UserId`) is unaffected because its
source is never opaque. Regression:
`test_bare_opaque_raw_struct_extraction_runtime`.

### N. `dyn` adapter passed a by-value receiver pointer without loading it (ICE)

Calling a `dyn Trait` method whose impl declared a by-value receiver of a
`struct`, `enum`, `char`, `union`, `array`, `optional`, `pack` or `string`
(anything other than `int`/`bool`/`float`/`slice`) failed IR verification with
`E5001: Call parameter type does not match function signature`. In
`CodeGen::emitVtables` (`src/codegen/codegen.cpp`) the generated `.dyn` adapter
`switch (types_.kindOf(hir_fn->params[0]))` loaded the receiver from the data
pointer only for `Slice`/`Bool`/`Int`/`Float`; every other by-value kind fell to
`default: receiver = adapter->arg_begin();`, handing the raw `ptr` data slot to
a call that expects the concrete by-value type. Fix: the `default` branch now
emits `builder.CreateLoad(param0Type, arg_begin())`, matching the primitive
branches, so the concrete value is recovered before the call. The `Dyn`
receiver (fat-pointer rebuild) and pointer/`value_is_address` cases are
unchanged. Regressions: `test_dyn_trait_by_value_struct_receiver_dispatch_runtime`,
`test_dyn_trait_by_value_char_and_enum_receiver_runtime`.

### O. Scalar float `!=` used an ordered comparison, so `NaN != NaN` was false

`NaN != NaN` is true under IEEE-754, and the aggregate path (`not(fcmp oeq)`)
and the VM (`!(l <= r && l >= r)`) both agree. The scalar path in
`CodeGenEmit::emitBinary` (`src/codegen/codegen-emit-expr.cpp`) used
`builder_.CreateFCmpONE` for `Ne`, which is *ordered* and therefore false when
either operand is NaN, so a bare `f32`/`f64` `a != a` returned false while a
float nested in a struct returned true. Fix: `Ne` now emits `CreateFCmpUNE`
(unordered-or-not-equal), matching the aggregate path and the VM. Regression:
`test_float_nan_comparison_runtime`.

### P. Direct method call with a by-value receiver passed the address (ICE)

A direct (non-`dyn`) call to an impl method that declares a by-value receiver
(`fn say(self: Cat)`, `fn len(self: []char)`, `fn value(self: i32)`) failed IR
verification with `E5001: Call parameter type does not match function
signature`. In `HirLowerModern::lowerCall` (`src/sema/hir-lower-call.cpp`) the
receiver lowering always passed the *address* of the base (via
`lowerLValueAddr`), which is correct for a pointer receiver (`self` /
`self: *T`) but hands a `ptr` where the impl signature expects the concrete
by-value type. Fix: a `receiver_by_value` check (the callee's first parameter
lowers to a non-`Ptr` kind) now calls `lowerExpr(base_id)` so the concrete value
is passed. The pointer/optional/arrow paths are unchanged. Regression:
`test_direct_by_value_receiver_call_runtime`.

### Q. `char`/`enum` <-> float casts fell through unconverted (silent miscompile)

`var f: f64 = c as f64` for a `char` (and the same for an `enum`), and the
reverse `var c: char = f as char`, dropped the conversion entirely. In
`CodeGenEmit`'s `HirCast` branch (`src/codegen/codegen-emit-expr.cpp`) the
int<->float arms tested `from_kind == TypeKind::Int` / `to_kind ==
TypeKind::Int`, which excludes `Char` and `Enum` even though the int<->int arm
already treated all three as integers. A `char as f64` therefore reached the
fall-through `return value` and the emitted IR stored an `i8` into a `double`
slot (`store i8 %3, ptr %1` with `%1 = alloca double`), reinterpreting the bit
pattern instead of converting it; `f64 as char` stored a `double` into an `i8`
slot. The VM v2 path computed both correctly, so native and VM disagreed. Fix:
the two float arms now key on the existing `from_int`/`to_int` predicates
(`Int | Char | Enum`), so `char`/`enum` participate in `sitofp`/`uitofp` and
`fptosi`/`fptoui`. `char` is unsigned, so `f64 as char` emits `fptoui`.
Regression: `test_char_and_enum_float_cast_runtime`.

### R. `char` comparisons used signed ordering (native/VM divergence)

`emitBinary` (`src/codegen/codegen-emit-expr.cpp`) derived a comparison's
signedness by matching only `TypeKind::Int`, so a `char` (and a `char`-valued
enum) operand left `isUnsigned` false and emitted a signed `icmp`. `char` is
unsigned, so `a > b` for two `char` values above 127 (e.g. `200 as char` vs
`10 as char`) emitted `icmp sgt` (false, since 200 is negative as i8) while the
VM compares `char` unsigned and returns true. Fix: the signedness probe now
keys on every integer-shaped kind (`Int`, `Char`, `Enum`) and reuses
`isSignedType`, which resolves an `Enum` through its underlying width. A signed
enum keeps its signed comparison (`icmp sgt`/`slt`). Regression:
`test_char_and_enum_comparison_signedness_runtime`.

### S. A failed const initializer was re-reported as a second verifier ICE

A `const` whose initializer is not a constant expression (`const B: i32 = A;`
before `A` is declared, directly or inside a struct literal such as
`const P0: P = P { x: A, y: 4 };`) is correctly diagnosed with a precise
`E5001 const initializer ... is not a constant expression`. But `emitConstGlobals`
in `src/codegen/codegen.cpp` had already created the global with internal
linkage and no initializer, which is itself invalid IR, and its failure branch
did not set `invalidIR_`. `verifyWholeModule()` therefore ran and emitted a
second, misleading `E5001 IR verification failed ... Global is external, but
doesn't have external or weak linkage!` on top of the real message. Fix: the
failed-initializer branch now sets `invalidIR_`, matching every other emit
failure path, so `verifyWholeModule()` short-circuits and only the precise
diagnostic is reported. Regressions: `test_forward_const_reference_reports_one_ice`,
`test_forward_const_in_aggregate_reports_one_ice`.

### T. VM `dyn` adapter skipped by-value `char`/`enum` receivers (silent wrong answer)

The VM v2 analog of bug N. In `lowerModule` (`src/vm/hir-to-vm.cpp`) the
dynamic-adapter eligibility check emitted an adapter only when the receiver
kind was `Slice`, `Bool`, `Int`, or `Float`. A `char` or `enum` receiver is
also a narrow by-value scalar whose concrete ABI wants the value in the
receiver register, while the vtable slot always hands over a *data pointer*.
With no adapter the concrete method received the pointer's low byte, so
`'A'` (65) came back as 32 and an enum discriminant collapsed to 0 (native was
correct, the VM was silently wrong). Fix: `Char` and `Enum` are now in the
adapter eligibility list, so the generated adapter loads the value from the
data pointer exactly like native `emitVtables`'s `default:` branch.
`kVmSemanticVersion` is 6. Regressions:
`test_vm_v2_dyn_by_value_char_and_enum_receiver` and the
`dyn_char_receiver_value`/`dyn_enum_receiver_value` parity cases.

### U. VM array-returning functions returned a pointer into the callee frame

An array's register holds its element base pointer, so an array is
address-valued like a struct. The by-value return ABI keyed only on
`isAggregateType`, which excludes arrays, so an array-returning function never
allocated a caller-owned result slot: the callee returned its own base pointer
(storage in its frame, reclaimed on return) or, for a pass-through
`fn pass(a: [3]i32): [3]i32 { return a; }`, aliased the caller's argument. A
callee-built `[3]i32` read garbage (native `5`, VM `1`), and a pass-through
return observed later writes to the source (`raw b[0]` was 99 after the caller
wrote `a[0]`). Native copies the array by value. Fix: the return ABI now keys
on `isPointerValued` (aggregates **and** arrays) at every decision site
(`prepareFunctionRegisters`, the caller result-slot allocation, the callee
`Ret` copy, dyn-adapter eligibility, and the `lowerDynCall` result guard).
`kVmSemanticVersion` is 7. Regressions:
`test_vm_v2_array_return_copies_by_value` and the `array_return_by_value`
parity case.

### V. VM array binding aliased the source instead of copying (silent wrong answer)

The VM analog of value semantics for arrays. An array's register held its
element base pointer and arrays were *not* memory-backed, so a by-value binding
`var b: [3]i32 = a;` (or a later `b = a`) just moved the source base pointer
into `b`'s slot. Writing one array was then visible through the other, while
native copies the elements. `raw a[0] = 99; return raw b[0];` returned 99 (VM)
instead of 5 (native), and the mirrored probe returned 99 instead of 5. Fix:
arrays are now memory-backed slots like aggregates. `isMemorySlotType` includes
`isPointerValued` (aggregates and arrays), so the prologue allocates a fresh
slot per array binding and the initializer/assignment path copies the elements
via `copyBytes`, matching the struct path. A zero-sized slot (an empty array, or
a struct whose only field is one) is valid: `layoutSize` keeps reporting
`@sizeOf([0]T) = 0` (native fidelity), and the prologue allocates a minimum of
one byte so the slot still has a distinct, non-null address. This changed the
`raw` out-of-bounds index behavior: with the array now in its own slot, a `raw`
OOB read is plain UB (the VM only traps past the arena, not per-array), so the
`must`-checked index (which yields null then traps with `R10003`) is the VM's
actual out-of-bounds guarantee. `kVmSemanticVersion` is 8. Regressions:
`test_vm_v2_array_binding_copies_by_value` and the `array_binding_by_value`
parity case.

### W. VM slice `==`/`!=` compared only the data pointer (silent wrong answer)

A slice is a `{ptr, len}` descriptor. Native codegen lowers a slice to an LLVM
`{ptr, i64}` struct, so `==`/`!=` on two slices compares both halves through the
structural-equality path. The VM keeps a slice as a `{ptr, len}` register pair
and is deliberately not address-backed, but its `==`/`!=` handling only covered
`isPointerValued` aggregates/arrays and fell through to the scalar comparison
for a slice. That compared the pair's pointer register alone, so two slices over
the same buffer with different lengths compared equal. Repro:
`var a: [4]i32 = [1,2,3,4]; let s = raw a[0..2]; let t = raw a[0..4];
if (s == t) ...` returned true in the VM and false natively (and `s != t` the
mirror). Fix: a dedicated slice branch in `lowerBinary` compares the pointer
halves and the length halves and ANDs them, negating for `!=`. This surfaced a
second, related gap: a slice-typed struct field was stored and read as a bare
pointer (`lowerStructLiteral` stored only the pointer half; `HirField` loaded
only the pointer half), so `@lengthOf(w.data)` and slice-field equality were
wrong once the field was read. Both paths now move the full `{ptr, len}` pair.
The same omission existed for a `?[]T` payload: `lowerMakeSome` stored only the
pointer half, so the length read back as uninitialized (`must`-unwrapped
`@lengthOf` gave garbage). `lowerMakeSome` now stores both halves too.
`kVmSemanticVersion` is 9. Regressions: the `slice_equality_compares_length`,
`slice_struct_field_roundtrip`, and `optional_slice_payload_roundtrip` parity
cases.

### X. VM silently wrapped 128-bit integer arithmetic (silent wrong answer)

The VM v2 register model is 64-bit (`ValueType::I64`, registers are
`std::vector<int64_t>`), so any `u128`/`i128` value whose computation exceeds
64 bits silently wrapped while the native path computed the full width.
Repro: `let a: u128 = 9223372036854775807; let c: u128 = a * 4; let d: u128 =
c / 4; if (d == a) { return 1; }` returned 1 natively and 0 in the VM (the
`a * 4` result wrapped). A second probe (`a + a + a + a` then `/ a`) returned 4
natively and 1 in the VM. There is no 128-bit register or memory layout in v2,
so emulating it is out of scope. Fix: a module-level reachability scan
(`moduleUsesWideInt` in `src/vm/hir-to-vm.cpp`) rejects any reachable function
whose signature or any expression's recorded type mentions a 128-bit integer
or float, directly or nested inside a struct/pack/union/array/slice/optional/
enum/alias/nominal. `lowerModule` then fails loudly with status 5 and
`128-bit integers and floats are not supported in VM v2 lowering` instead of
miscompiling, matching how the VM already rejects other unrepresentable
constructs. `kVmSemanticVersion` is 10. Regressions:
`test_vm_v2_rejects_128_bit_integers` and the `wide_integer_rejected` parity
case.

The scan walks the whole expression graph, not just top-level block
instructions, because layout constants appear as nested operands. That matters
for `@sizeOf`/`@alignOf`/`@offsetOf`: their *result* type is `u64`, but the
queried type lives in the intrinsic node, so a naive scan missed
`@sizeOf(u128)` (the VM reported 8 where native reports 16) and
`@sizeOf(StructWithU128)`. `moduleUsesWideInt` now checks both the intrinsic's
`operand_type` and its queried `type`, and recurses through every operand.
Regression: the `wide-sizeof`/`wide-sizeof-struct` cases in
`test_vm_v2_rejects_128_bit_integers` and the
`wide_integer_layout_query_rejected` parity case.

### Y. VM state tail transfer lost a by-value aggregate argument (silent wrong answer)

A `state` handler that ends in `jump S(...)` is a tail transfer: the VM resets
the outgoing frame's arena watermark before the target runs. A by-value
aggregate or array argument is a guest pointer into that frame (the VM's
aggregate ABI passes a base pointer, and the callee's prologue `MemCopy`s the
bytes out), so the target read the argument from storage that had already been
freed and possibly reused. Repro: `struct Big { a: i64, b: i64 }`, a state
`S(n, b)` that `jump S(n - 1, b)`s, `dock S(1, b)` from `main` with `b = {a:10,
b:32}` returned 42 natively and 0 in the VM (`b.a as i32` read 0). An array
argument diverged the same way; a `dock` (a normal, non-tail call) is fine
because the caller's frame stays live, and slices are fine because their
`{ptr, len}` pair points into caller-owned storage. Fix: `lowerCall` rejects a
tail transfer whose callee has any by-value aggregate or array parameter, with
status 5 and `state tail transfer with a by-value aggregate argument is not
supported in v2 lowering`, instead of miscompiling. `kVmSemanticVersion` is 12.
Regression:
`test_vm_v2_rejects_state_tail_transfer_with_aggregate_argument` and the
`state_tail_transfer_aggregate_argument_rejected` parity case.

### AA. i128/u128 literal in [2^63, 2^64) sign-extended instead of zero-extended

`CodeGenEmit::emitLiteral` (`src/codegen/codegen-emit-expr.cpp`) built the LLVM
constant with `llvm::APInt(bits, static_cast<uint64_t>(lit.i), is_signed,
implicitTrunc=true)` where `is_signed` was the *target* width's signedness.
`HirLiteral.i` holds the literal's **magnitude** (a `-` is a separate unary node
over a positive magnitude literal), so sign-extending the 64-bit magnitude to a
128-bit target corrupts every literal whose magnitude lands in `[2^63, 2^64)`.
Repro: `let a: i128 = 9223372036854775808;` became negative; and
`let a: i128 = -9223372036854775809;` (unary `-` over the magnitude
`9223372036854775809`) flipped sign once the operand was negated. Widths `<= 64`
were unaffected because `implicitTrunc` keeps the low 64 bits, so both
extensions agree there. Fix: pass `isSigned=false` so the magnitude is
zero-extended. Sema still rejects magnitudes at or above `2^64` (`E0004`), so
the truncation only ever realises an accepted bit pattern. Regression:
`test_128_bit_literal_sign_extension_runtime` in `tests/test-codegen.cpp`.

### AB. Scalar `as` cast into a tagged union dropped the member tag (silent wrong answer)

A non-union member cast into a tagged union (`let u: U = x as U`, where `x` is
one of `U`'s members) lowered in `HirLowerModern::lowerCast`
(`src/sema/hir-lower-expr-value.cpp`) to a `HirUnionCast` that never recorded
its member index. The `U{x}` constructor path in `lowerStructLiteral`
(`src/sema/hir-lower-expr-agg.cpp`) sets `cast.member_index` via
`taggedMemberIndex`, but the `as` path left it at the `~0U` default. Codegen
then wrote tag `0` (coincidentally member 0) and the VM wrote `~0U`, which
matches no member, so `u is <member>` disagreed: `let x: bool = true; let u: U
= x as U; if (u is bool)` was true natively and false in the VM (and the
reverse for a member at index 0, which native reported as member 0 regardless
of the real source member). Fix: set `cast.member_index = taggedMemberIndex(type,
from)` when the target is a union and the source is not, mirroring the
constructor path. Regressions: `test_tagged_union_member_cast_sets_tag_runtime`
in `tests/test-codegen.cpp` (index 2 member and index 1 member).

### AC. Addressing a member cast into a tagged union dropped the member tag

The address path of the same cast (`let p: *U = &(x as U)`) lowered through
`CodeGenEmit::emitAddrOf` (`src/codegen/codegen-emit-agg.cpp`), which wrote the
payload into the union storage but not the member tag, unlike the value path
(`HirUnionCast` in `emitExpr`). A later `is <member>` through the pointer read
member 0 for any source member, so `let x: bool = true; let p: *U = &(x as U);
let v: U = raw p[0]; if (v is bool)` was false. Fix: `emitAddrOf` now writes the
member tag exactly as the value path does, gated on a tagged union and a set
`member_index`. Regression: the `addr.zithm` case added to
`test_tagged_union_member_cast_sets_tag_runtime` in `tests/test-codegen.cpp`.

### AD. VM stored a radix literal at its magnitude without narrowing to the type

`lowerLiteral` (`src/vm/hir-to-vm.cpp`) emitted a `Char`/`Int` literal's
`lit.i` magnitude directly (`LoadConstI32` when it fit 16 bits, the i64 pool
otherwise). Native `emitLiteral` (`src/codegen/codegen-emit-expr.cpp`) instead
truncates to the declared width and re-signs for a signed target, so a radix
bit-pattern literal such as `let x: i8 = 0xFF` is `-1` natively but was `255`
in the VM. `x < 0`, `x >> 1` and `x as i32` all then diverged. Fix: mask
`lit.i` to `intWidthOf(type)` and re-sign when `!isUnsignedIntType` before
emitting, a no-op for in-range decimal literals and for 64-bit values.
Regression: `test_vm_v2_radix_literal_narrowed_to_type` in
`tests/test-vm-v2.cpp`.

### AE. VM negation and bitwise-not did not wrap narrow integers

The add/sub/mul/shift path already masks a narrow result back to its declared
width, but `Op::Neg` and `Op::BitNot` did not. Native `CreateNeg`/`CreateNot`
operate at the LLVM type width, so `i8` -(-128) stays -128 and `~0u8` is 255.
The int64 register model instead produced 128 and -1, so `var x: i32 =
-2147483648` compared `>= 0`, `~0u8` compared `!= 255`, and an `i8` negated
INT_MIN disagreed with native. Fix: the `HirUnary` lowering (`lowerOperand` in
`src/vm/hir-to-vm.cpp`) packs the width class and signedness into the
instruction's `e` field for `Neg`/`BitNot` (logical `Not` stays untouched), and
both interpreter loops plus the native-dispatch fast path
(`executeNativeSimple`) in `src/vm/vm-v2.cpp` apply `wrapArithResult`. A float
operand keeps width class 0, so the mask is a no-op. Regression:
`test_vm_v2_narrow_unary_wraps` in `tests/test-vm-v2.cpp`.

### AF. VM/interp run path truncated captured output at the first NUL byte

`zithc run`/`execute` flush a VM v2 or HIR-interpreter program's captured
stdout with `std::fputs(result.output.c_str(), stdout)`
(`src/cli/cmd/run.cpp`). `fputs` stops at the first embedded NUL, so a program
that printed `putchar(0)` lost that byte and everything printed after it, while
the native path (which writes straight to the process stdout) kept the whole
stream. Repro: `putchar(65); putchar(0); putchar(66)` printed `AB` natively but
only `A` under `--virtual-machine` and `--interpreted`. Fix: both sites use
`std::fwrite(result.output.data(), 1U, result.output.size(), stdout)`. The other
captured-output sites (`tool.cpp` test runner, `wasm/playground.cpp`) already
used `fwrite`/moved the string. Regression:
`test_run_virtual_machine_preserves_embedded_nul_output` in
`tests/test-cli-commands.cpp`.

### AG. VM built a tagged layout for the `?dyn T` niche optional

`?dyn T` is a niche optional: shared HIR lowering
(`HirLowerModern::isNicheOptional` in `src/sema/hir-lower-expr-value.cpp`) and
native `CodeGenType::lower` (`src/codegen/codegen-type.cpp`) treat the value as
the fat pointer itself, with `None` its null sentinel, so `@sizeOf(?dyn T)` is
16. The v2 VM's `isNicheOptional` (`src/vm/hir-to-vm.cpp`) listed only
`TypeKind::Ptr`, so it built a tagged `{payload, tag}` layout (17 bytes) for
`?dyn`. The HIR-synthesised `is null` lowers to `Eq(value, MakeNone)`; the VM
compared two distinct block addresses instead of the sentinel, so a present
value read as absent (native `75Yn` vs VM `05Yy`) and `@sizeOf(?dyn)` reported
17. Fix: the VM now treats `?dyn T` as a niche (`isNicheOptional`,
`layoutSize` 16/align 8, `scalarElementSize` = layout size), represents `None`
with a shared all-zero fat-pointer block (`Op::LoadNullDyn`, matching native's
null data pointer), and byte-compares the 16-byte block for `?dyn ==`/`!=`.
Regressions: `optional_dyn_niche_present_and_absent`,
`optional_dyn_niche_sizeof_and_roundtrip` in `tests/test-stdlib-parity.cpp`,
both verified to fail when the fix is reverted.

### AH. VM materialized a fresh vtable per `MakeDyn`, so `dyn ==` diverged

Native shares one vtable global per (trait, impl) pair, so two `dyn` values
built from the same object compare equal. The v2 VM's `lowerMakeDyn` allocated a
fresh vtable block per `MakeDyn`, so the fat pointer's vtable word held a
different address each time and `dyn ==` compared unequal (native `Eo`, VM
`No`; repro `/tmp/dyn_eq2.zithm` `ABC` vs `AbC`). Fix: the VM now materializes
one shared module-level vtable block per HIR vtable (`Module::vtableSlots`) and
`MakeDyn` stores its stable address via the new `Op::LoadVtable`, giving the
vtable pointer a stable identity like native's vtable global. `?dyn T` `None`
uses the sibling `Op::LoadNullDyn`. `kVirSchemaVersion` 2->3 (vtable table added
to the cached layout), `kVmSemanticVersion` 12->13 (a v12 cache materialized
per-`MakeDyn` vtables and must re-lower). Regression:
`dyn_vtable_identity_equality` in `tests/test-stdlib-parity.cpp`, verified to
fail when the fix is reverted.

### AI. VM `printf`/`snprintf` `%g` used `std::to_string`, not C `%g`

Native lowers `printf`/`snprintf` to the libc call, so `%g` renders with C's
default general format (precision 6, trailing zeros trimmed, shortest of
fixed/scientific: `3.5`, `1e+06`, `0.00001`, `123457`). The v2 VM formatted the
argument with `std::to_string(double)`, which always emits six fixed decimals,
so `printf("%g", 3.5)` printed `3.500000` (native `3.5`). Fix: a new
`formatGeneralDouble` helper in `src/vm/vm-v2.cpp` delegates to
`std::snprintf("%g")`, used by both the `formatVariadic` (`printf`) path and
`externSnprintf`. Regression: `printf_general_format_matches_libc` in
`tests/test-stdlib-parity.cpp`.

The `%g`-only and 64-bit-only limitations described here were superseded by
entry AM, which routes every conversion through the host `snprintf` and
applies C's `int` promotion.

### AJ. VM extern `putchar`/`puts`/`snprintf` returned the wrong value

Three libc return values diverged silently between the v2 VM's extern handlers
and native (which lowers the calls to real libc):

- `putchar` returned 0 instead of the byte written as `unsigned char` widened
  to `int`, so `putchar('A')` read back 0, not 65.
- `puts` returned 0 and *trapped* on an empty string; libc returns a
  nonnegative count (characters plus the newline, so `puts("")` returns 1) and
  succeeds for the empty string.
- `snprintf` returned the truncated length; C returns the untruncated length
  (and writes nothing, still returning the length, for size 0).

Fix in `src/vm/vm-v2.cpp`: `externPutchar`/`externPuts` set `result`;
`externSnprintf` and the two variadic dispatch sites (`printf`/`snprintf`)
capture the full formatted size before truncation and skip the write when the
capacity is 0. Regression: `extern_return_values_match_libc` in
`tests/test-stdlib-parity.cpp` and
`test_vm_v2_extern_putchar_puts_return_values` in `tests/test-vm-v2.cpp`.

### AK. Cached empty string literal hydrated as an unrelated string

`ArtifactBuilder::internString` (`src/cache/artifact-builder.cpp`) returned 0
for the empty string, but every `name_id` field uses 0 as the "no string"
sentinel. An empty string literal therefore serialized with `name_id = 0` and,
on hydration (`CompilationSession::hydrateFromArtifact`,
`src/session/persistent-cache.cpp`), resolved to `art.strings[0]` (some
unrelated real string). Symptom: after a native `zithc run` populated
`.zith-cache/`, an in-process VM run that hydrated the artifact printed
`puts("")` as `puts` plus newline. The CLI `execute --virtual-machine` path did
not reproduce it because it recompiles rather than hydrating the same way.
Fix: intern the empty string as a real table entry (drop the `if (s.empty())
return 0;` short-circuit) and bump `kMetadataSectionSchemaVersion` to 6 so
stale on-disk artifacts are rejected and rebuilt instead of read back wrong.
Regression: `test_empty_string_literal_round_trip` in `tests/test-cache.cpp`,
plus the parity case above (its empty literals now hydrate correctly).

### AL. VM `strcmp`/`strncmp`/`memcmp` returned a sign, not the byte difference

C's `strcmp`/`strncmp`/`memcmp` return `(unsigned char)a - (unsigned char)b`
of the first differing bytes (or the terminating-NUL comparison for a prefix),
not a normalised -1/1. Native lowers the calls to libc, so a caller that reads
the magnitude (a common hand-written-C idiom) saw `-1`/`1` from the VM where
native gives e.g. `strcmp("a","c") == -2`, `strcmp("z","a") == 25`,
`strcmp("ab","abc") == -99`, `strcmp("","a") == -97`. Fix in
`src/vm/vm-v2.cpp`: `compareBytes` (`strncmp`/`memcmp`) and `externStrcmp`
return the byte difference, including the NUL-terminator case for a prefix.
Regression: `extern_comparison_magnitudes_match_libc` in
`tests/test-stdlib-parity.cpp` and
`test_vm_v2_ffi_comparisons_return_byte_difference` in `tests/test-vm-v2.cpp`.

### AM. VM `printf`/`snprintf` trapped on `%c`/`%x`/`%s`/`%o`/`%f` and ignored C's `int` promotion

Native lowers `printf`/`snprintf` to libc, so every conversion is rendered by
the host C library. The v2 VM's `formatVariadic` only understood `%u`/`%d`/`%g`
and returned false for anything else, so `printf("%c", 65)` (and `%x`, `%X`,
`%o`, `%s`, `%f`, `%.2f`, width/precision flags) *trapped* under
`--virtual-machine` where native printed the value. It also ignored C's default
argument promotion: an integer conversion without a length modifier must read
the low 32 bits (the promoted `int`), but the VM formatted the whole 64-bit
register, so `printf("%u", -1i32)` printed `18446744073709551615` where native
printed `4294967295`. A `%s` argument (a guest offset) was not read from linear
memory either.

Fix in `src/vm/vm-v2.cpp`: `formatVariadic` now parses flags, width, precision
and the length modifier, then delegates the actual rendering to the host
`snprintf` (the exact reference native links) through a new `appendSnprintf`
helper that sizes the result with a null-buffer `snprintf`. Integer conversions
read the width the modifier implies (`hh`/`h` 8/16 bits, none 32, `l`/`ll`/
`z`/`t`/`j` 64) and sign-extend or zero-extend from that width; `%s` reads a
NUL-terminated guest string; float conversions memcpy the register as a
`double`. `externSnprintf` (the scalar dispatch, which carries one variadic
value) now shares the same helper instead of matching `%u`/`%d`/`%g` by
substring. Regressions: `printf_conversions_match_libc` in
`tests/test-stdlib-parity.cpp` and `test_vm_v2_extern_printf_conversions` in
`tests/test-vm-v2.cpp`.

Residual (documented, not fixed): a width-mismatched specifier still differs.
`printf("%ld", x)` where `x` is an `i32` prints the whole 64-bit register in
the VM (`-1`) while native's ABI zero-extends the 32-bit argument to 64 bits
(`4294967295`). This is a C programmer bug (specifier/argument width must
agree), and the VM variadic row widens every argument to a 64-bit register,
losing the declared width before the conversion is chosen. It only surfaces
when the specifier names a width the argument does not have.

### AN. Leaf `else (cond) { body }` dropped the guarded body (silent wrong answer)

`else if` is spelled `else (cond) { ... }` in Zith--. When such an `else` has a
condition but no chained `else` tail (the AST operands are `[cond, then, else_cond,
else_body]`, size 4), `HirLowerModern::lowerIf` in
`src/sema/hir-lower-block.cpp` emitted the else-condition branch with
`then_block == else_block == merge_block`. That terminates the block at the
branch, and the subsequent `lowerExpr(else_value)` lowered the body into the
already-terminated block as dead code, so the guarded value was never stored.
Native and VM were both wrong (the bug is in HIR lowering, upstream of both).
The `if (occ) { ... } else (not del) { return null; }` idiom in
`stdlib/soon/collections/hash-map.zithm` (`findIndex`) silently dropped its
`return null`. Fix: route the true arm to a dedicated `else_body_block` and the
false arm to `merge_block`, then lower the body into that block. Regression:
`test_leaf_else_condition_lowers_body_into_its_own_block` in
`tests/test-hir-lower-modern.cpp` (the pre-existing
`test_else_condition_lowers_to_branch_and_merge` only covered the chained
`else (b) {} else {}` form).

### AO. Per-function HIR slot ids collided in the module-global attr table (wrong answer at -O1+)

`HirAttrs::slots_` (`src/hir/hir-attrs.hpp`) is a single module-global
`DynArray<HirSlotAttrs>` keyed by `HirSlotId`, but `HirLowerModern` reset
`next_slot_ = 0` at the start of every function body
(`src/sema/hir-lower-modern.cpp` `lowerFunctionBody`, and `buildTestDriver`).
Every function therefore reused ids 0,1,2,... and a later function's `slot(s)`
overwrote an earlier one's residual ownership facts. In
`stdlib/soon/collections/hash-map.zithm` the mutators `put`/`putOrGrow`
(`lend self`) and the reader `get` (`view self`) both took slot 0, so `get`'s
`view` clobbered the mutators' `lend`. `CodeGenEmit::registerParams`
(`src/codegen/codegen-emit-stmt.cpp`) then saw `View` for the mutators and added
LLVM `readonly` to their `self` pointer, so at `-O1`+ the writes to the map were
dead-code eliminated and `hash-map.zithm` returned 5 (a stale, empty map). At
`-O0` it was correct, which is why the example suite (which runs at `-O0`) did
not catch it. The HIR verifier already models slot ids as module-wide
(`module_slots` in `src/hir/hir-verify.cpp`), so the fix is to keep the counter
module-wide (never reset it per function).

Fix: `src/sema/hir-lower-modern.cpp` no longer resets `next_slot_`;
`hir-lower-modern.hpp` documents the invariant; `hir-lower-test.cpp` drops its
reset too. Regression: `test_param_slot_ownership_is_not_shared_across_functions`
in `tests/test-hir-lower-modern.cpp` (asserts a `lend` and a `view` parameter get
distinct slots and keep their ownership attrs), and an explicit `-O2` run of
`examples/hash-map.zithm` in `tests/test-examples.cpp`. Both fail with the reset
restored and pass without it.

Because the ids are now module-wide, the VM v2 register builder
(`prepareFunctionRegisters` in `src/vm/hir-to-vm.cpp`) would otherwise size each
function's slot arrays to the module-wide max. It now tracks the function's
lowest id (`LowerState::slotBase`) and indexes every slot array by
`slot - slotBase`, so a function only allocates registers for the slots it uses.
The native codegen `CodeGenEmit::slots_` grows only to the current function's
max id (it is per-function and freed after), so it was left as-is.

### AP. Range guards on unsigned values compared signed (silent wrong answer, native and VM)

The comparison nodes synthesized for a range guard carried no `operand_type`,
so both backends fell back to the boolean result type for signedness
(`bin.operand_type != kInvalidType ? bin.operand_type : bin.type`). The result
type is `bool`, and `isSignedType(bool)`/`isUnsignedIntType(bool)` are false, so
every synthesized `<`/`<=`/`>`/`>=` compared its operands *signed*. A `u64`
value at or above 2^63 then tested as less than a small positive bound:

```zith
let x: u64 = 9223372036854775808u64;   // 2^63
let hi: u64 = 9223372036854775908u64;  // 2^63 + 100
if (x in 1u64..hi) { return 1; }       // unsigned: true; signed: false
```

returned 0 at `-O0`, `-O2` and on the VM, while the explicit
`x >= 1u64 and x <= hi` returned 1 on all three. The `when` range arm and the
`for (i in lo..hi)` bounds had the same defect. Signed operands were unaffected
(the signed fallback happened to be correct).

Affected synthesis sites, all fixed by setting `operand_type` to the compared
value's type (never `bool`):

- `src/sema/hir-lower-expr-value.cpp` `lowerBinary` `in` operator over a range
  literal (the confirmed case): `operand_type = typeOfExpr(expr.operands[0])`.
- `src/sema/hir-lower-block.cpp` `lowerWhenCondition` range island and the
  direct `Range` when-condition: `operand_type = subject_type`.
- `src/sema/hir-lower-block.cpp` `for (i in lo..hi)` counter bounds:
  `operand_type = loop_type`.

The bounds-check comparisons in `hir-lower-expr-access.cpp` and the `i32_binary`
helper in `hir-lower-test.cpp` already set `operand_type`, so they were correct.
Regression: `test_unsigned_range_guard_comparison` in `tests/test-codegen.cpp`
and the `unsigned_range_guard_above_i64_max` parity case in
`tests/test-stdlib-parity.cpp` (both fail before the fix, pass after).

### AQ. A `(null)` when pattern on an optional subject was an internal compiler error

A `when` case whose pattern island is the bare literal `null` on an optional
subject (`when (s) { (null) ..., (_) ... }`) reached `lowerWhenCondition`'s
fallback equality path: it lowered the `null` island to a `Never`-typed
`HirLiteral` and emitted `subject == <literal>`. Neither backend can emit a
`Never` literal, so native aborted with `E5001` ("failed to emit the terminator
of a block") and the VM rejected it as "unsupported literal type in v2
lowering". Every such program failed to compile at `-O0`, `-O2` and on the VM;
`== null` / `is null` on the same subject were correct.

The pattern desugars to the absence test `subject == null`, so
`lowerWhenCondition` now special-cases a `null` island when the subject is
optional and builds the test from the spilled subject: a niche optional
(`?*T`, `?dyn T`) compares the subject against `MakeNone` with `Ne`, and a
`{payload, tag}` optional reads the tag field, both negated. This mirrors the
existing `lowerIsNull` / `== null` lowering. A `(null)` pattern on a non-optional
subject is still the sema `E3001` mismatch.

Fix: `src/sema/hir-lower-block.cpp` `lowerWhenCondition`. Regression:
`test_when_null_pattern_on_optional` in `tests/test-codegen.cpp` (present
optional, null optional, niche optional pointer) and the
`when_null_pattern_on_optional` parity case in `tests/test-stdlib-parity.cpp`
(both fail before the fix, pass after).

### AR. Array-to-slice coercion at a call argument passed a zero-length slice in the VM

An implicit array-to-slice coercion at a call argument (`sum(arr)` where
`fn sum(a: []i32)`) passed a valid `{ptr, len}` pair in HIR (the sema lowering
builds a `HirMakeSlice`), but the VM copied only the pointer half into the
callee's argument window, so the length register read back as 0. Native printed
the correct sum/length, the VM printed `0`. The register width of an argument
was decided in `lowerCall` from `call.argument_types[i]`, which holds the
*source* argument type; for a coerced argument that is the array type, so the
width was 1 instead of 2. The callee's prologue (`prepareFunctionRegisters`)
correctly reserves two registers per `[]T` parameter, so the caller
under-supplied the length word.

The fix derives the width from the callee's declared parameter type
(`hirFn.params[i]`) in addition to the existing variadic-slice and
`argument_types` checks. The receiver, when present, is `args[0]`/`params[0]`
on both sides, so indices stay aligned. Passing an explicit slice or iterating
a local array was never affected.

Fix: `src/vm/hir-to-vm.cpp` `lowerCall`. Regression: the
`array_to_slice_call_argument` parity case in `tests/test-stdlib-parity.cpp`
(fails before the fix, passes after).

### AS. Array spread into a variadic slice was rejected by the VM

Forwarding an array into a variadic slice with the explicit `...` marker
(`sum(...values)` where `values: [N]T` and `fn sum(rest: [...]T)`) ran
natively but the VM failed to lower it with "invalid variadic slice plan in v2
lowering". The plan is valid: the same array-to-slice coercion class as AR
records the *source* array type in `call.argument_types[variadicSliceParam]`,
and the v2 lowering's variadic-plan guard accepted the plan only when that
recorded type was already a slice. Passing an existing `[]T` (`sum(...s)`) or
an auto-collected tail (`sum(1, 2, 3)`) was never affected.

The guard now accepts a slice on either the callee parameter
(`hirFn.params[variadicSliceParam]`) or the recorded argument type, and the
argument-width loop already derives the two-register `{ptr, len}` width from
the callee parameter (fix AR), so the forwarded array is passed as a full
slice. Method receivers (`(&a).add(...values)`), a fixed parameter before the
slice (`tagged(base, ...values)`), and `u8`/`f64` element types all agree.

Fix: `src/vm/hir-to-vm.cpp` `lowerCall`. Regression: the
`variadic_slice_array_spread` parity case in `tests/test-stdlib-parity.cpp`
(fails before the fix, passes after).

### AT. Array whose element is a slice (`[N][]T`) was rejected or mis-read by the VM

An array whose element type is a slice (`[N][]T`, and the slice form
`[][]T`) stores each element as the 16-byte `{ptr, len}` pair a slice occupies
in memory. The VM v2 lowering modelled a slice as a register-backed
`{ptr, len}` pair but did not know that a slice can also live in memory as an
array element, so three paths diverged from native:

- `arrayElementSize` and the `lvalueAddress` index path returned 0 for a
  `Slice` element (only `scalarElementSize`/`isPointerValued` were consulted),
  so `a[i] = s` failed with "unsupported index assignment in v2 lowering" and
  a read of `a[i]` reported "unsupported array index in v2 lowering".
- The borrowed `for (row in grid)` binding lowers to `Deref(Ref(grid[i]))`, and
  the `Deref` lowering loaded only the pointer half of the slice. The length
  register was left stale, so `@lengthOf(row)` and a by-value copy of `row`
  read garbage. Because the loop body produced no visible effect, the whole
  body could vanish from the emitted VIR (the loop ran but did nothing).

The fix sizes a slice element with `typeSize` (stride 16), stores/loads the
`{ptr, len}` pair through `storeSlicePair`/`loadSlicePair`, and makes the
`Deref` lowering load both halves when the dereferenced type is a slice. This
is the array-of-slices analogue of AR (array-to-slice argument width) and AS
(variadic array spread): a slice value carried through memory rather than
registers.

Fix: `src/vm/hir-to-vm.cpp` (`arrayElementSize`, `lvalueAddress`, `Deref`
lowering, plus `storeSlicePair`/`loadSlicePair` helpers used by the array
literal, index-load, and assign paths). Regression: the
`array_of_slices_for_in_and_assignment` parity case in
`tests/test-stdlib-parity.cpp` (fails before the fix, passes after).

### AU. Assigning a `lend`/`view` for-in binding name was an internal compiler error

A `for (x in lend a)` / `for (x in lend s)` binding is an alias of the current
element, not a slot-backed local: the loop lowering records it in
`for_in_binding_aliases_` and reads/writes of the name go through the element
address. Reading the name and assigning a *field* of it (`p.x = ...`) already
used the alias, but assigning the bare name (`x = x + 100`) took the plain
`Name`-assignment path, which emitted a store into a slot that was never
allocated. HIR verification then failed with E5001 ("HIR slot use has no
function-local allocation" / "HIR slot attributes refer to an undefined slot"),
so *both* native and VM rejected the program with an internal-compiler-error
message. `for (x in lend a) { x = ... }` is the documented way to mutate the
element in place, so this was a correctness hole, not a value divergence.

The `Name` assignment path in `lowerAssign` now checks
`for_in_binding_aliases_` first and stores through `Deref(Ref(element))`, the
same address the read path uses. Mutation now reaches the underlying element on
both backends (nested `lend` loops, `lend` over an array, a slice, and a slice
passed by value all agree). A `view` binding still reports E4004 (read-only);
that is sema, unchanged.

Fix: `src/sema/hir-lower-expr-value.cpp` `lowerAssign`. Regressions:
`test_lend_for_in_binding_assignment_lowers_through_element` in
`tests/test-hir-lower-modern.cpp` (the verifier rejects the old store) and the
`lend_for_in_binding_mutation` parity case in `tests/test-stdlib-parity.cpp`.

### AV. Native codegen hung on `also` over a void `for`-stage pipeline

`xs |> for (x in it) { ... } also (expr)` is a pipeline whose stage is a `for`.
The `for` result is `void`, so `lowerPipe` allocates the `also` source slot
with type `void` (`HirSlotAlloca s : %void`) and the `also` reload is a no-op.
Native codegen still tried to materialize storage for that slot:

1. The alignment pre-check in `CodeGen::emit` called
   `CodeGenType::alignOf(void)`, and
2. `HirSlotAlloca` emission called `emitHoistedAlloca(lower(void))`.

Both reach `llvm::DataLayout`, whose `getABITypeAlign`/`getTypeAllocSize` have
no entry for `void` and loop forever, so the compiler pinned one core at 100%
CPU and never finished. The VM v2 path ran the same program correctly (the
void slot is register-backed and `lowerSlotValue` on it is harmless), so this
was a native-only release-blocking hang on valid input, not a value
divergence.

Fix: `CodeGenType::sizeOf`/`alignOf` return 0 for any type that lowers to
`void` (`src/codegen/codegen-type.cpp`), and `HirSlotAlloca` leaves a
void-typed slot unallocated while `HirSlotStore` skips storing a `void` value
(`src/codegen/codegen-emit-expr.cpp`). Regressions:
`test_also_over_void_for_stage_runtime` in `tests/test-codegen.cpp` and the
`also_over_void_for_stage` parity case in `tests/test-stdlib-parity.cpp`.

### AW. Struct field or array element of type `void` hung native codegen

Sema accepted `struct S { x: void }` and `struct S { x: [4]void }`, but a `void`
member gives the aggregate no layout: LLVM's `DataLayout::getTypeAllocSize`/
`getABITypeAlign` have no entry for `void`, so the native backend looped forever
(exit 124). The v2 VM ran both programs (its 8-byte-slot model gives `void` a
slot), so this was a native-only hang on input `check` reported as valid, not a
value divergence. The union path already rejected a `void` member for the same
reason.

Fix: reject `void`/`never` struct fields and array elements during sema
(`src/sema/sema-decl.cpp` for the declaration path, `src/sema/sema-type.cpp`
for the generic instantiation and array paths), mirroring the union check.
The generic instance keeps the offending field type instead of collapsing to
`error_type`, because the first instantiation is usually the suppressed
inference probe; the definitive pass then re-detects it on the cache-hit path.
Regressions: `test_void_struct_field_rejected`,
`test_void_array_element_rejected` and `test_generic_struct_void_field_rejected`
in `tests/test-enum-union-generics.cpp`.

### AX. Layout intrinsics over a generic instance used the template layout

`@sizeOf(Box<i32>)` returned 8 (the pointer-width template size) instead of 4,
`@offsetOf(Pair<i32,i64>, y)` was wrong, and `@sizeOf(Box<[100]i32>)` returned 8
instead of 400, silently under-sizing a 400-byte array. Root cause:
`HirLowerModern::lowerTypeExprConcrete` (`src/sema/hir-lower-types.cpp`) only
deferred to the module sema (which monomorphizes) for a *qualified* name, and
for a plain generic application used the raw `TypeTable::lowerTypeExprBare`,
which ignores `.arguments` and returns the registered template.

Fix: defer an unqualified generic application to the module sema too, but only
when none of its (nested) argument leaves names a type parameter in scope. A
`Slot<T>` inside `fn f<T>` must not be instantiated with the unresolved
parameter (that made codegen loop, exit 124); it falls through to the raw
lowering and `substituteCurrentInstance` reifies the enclosing instance.
Regression: `test_generic_instance_layout_intrinsics` in
`tests/test-codegen.cpp` covers `Box<i32>`, `Pair<i32,i32>`, `Pair<u8,u8>`,
`Box<[100]i32>`, `@offsetOf`, and `@sizeOf(Slot<T>)` inside a generic function.

### AY. A layout intrinsic over a compound type parameter hung or mis-sized

Inside `fn f<T>`, `@sizeOf([4]T)` and `@sizeOf(?T)` hung native codegen
(exit 124) and `@sizeOf(Box<[4]T>)` returned 4 instead of 16. Root cause: the
same `HirLowerModern::lowerTypeExprConcrete` (`src/sema/hir-lower-types.cpp`)
only deferred to the module sema for a `Name` expression. A compound
expression that mentions a type parameter (`[4]T`, `?T`) fell to the raw
`TypeTable::lowerTypeExprBare`, which has no scope for `T` and built
`[4]<invalid>`, whose layout looped. A generic application argument
(`Box<[4]T>`) went through the template path and dropped the array wrapper.

Fix: a non-`Name` expression that mentions an in-scope type parameter also
defers to the module sema, and the deferral sets the module sema's
`currentDeclId_` to the enclosing function so the parameter resolves;
`substituteCurrentInstance` then reifies the instance. Regression:
`test_generic_param_compound_layout_intrinsics` in `tests/test-codegen.cpp`
covers `[4]T`, `?T`, and `Box<[4]T>` inside a generic function.

### Signed division overflow (`INT_MIN / -1`, `INT_MIN % -1`): native traps, VM does not

Native lowers `a / b` to `sdiv`/`srem`, and x86 `idiv` raises SIGFPE on
`INT_MIN / -1` (exit 136 at `-O0`). The HIR interpreter divides the raw int64
and inherits the same hardware trap. The VM v2 `Div`/`Rem` path
(`src/vm/vm-v2.cpp`) guards only `right == 0`; it computes the overflow case
silently (e.g. `i32 INT_MIN / -1` returns 0 where native traps). This is *not*
a well-defined-behaviour divergence to pin: LLVM treats `sdiv` overflow as UB,
so native is itself unstable (at `-O1`+ the `sdiv` folds to `poison`, exit 44,
and `5 / 0` stops trapping). It is documented here rather than patched, since
there is no spec'd behaviour for the VM to match.

## Known issue (not fixed)

### Shift counts at or above the operand width diverge across engines

`x << s` / `x >> s` with `s >= bitwidth(x)` is undefined behaviour in LLVM IR
(the shift yields a poison value), and the C++ HIR interpreter
(`src/interp/hir-interpreter.cpp`) shifts the raw int64 without masking, so all
three engines pick their own answer. Native (x86) lowers the shift to a machine
`shl`/`shr`, which masks the count by the register width and produced `i32`
`1 << 40 == 256` and `i8 1 << 10 == 4`; the v2 VM masks the count by 63
(`right & 63`) regardless of the operand's declared width and then wraps, so
`i32 1 << 40 == 0` and `i32 256 >> 40 == 0`. For counts below the width all
three agree. There is no spec'd behaviour to match, so this was left as a
documented divergence rather than pinned to one engine's UB.

### Returning a `dyn`/`?dyn` built from a temporary is a use-after-return

`fn make(n: i32): dyn Speak { return Cat { n: n }; }` returns a fat pointer
whose data pointer is the spill slot in `make`'s own frame, so the caller
dispatches through a dangling pointer (observed exit 112/240, i.e. garbage).
This is inherent to the address-carrying `dyn` representation: the payload
lives wherever the concrete value was spilled, and the caller-side code does
not copy it into caller-owned storage. The scope-guard protocol
(`fn enter(var self): dyn Guard { return AG { }; }`) returns a `dyn` across a
function boundary, so it is affected whenever the guard carries state. Fixing
it needs an ownership/escape decision (caller-allocated result slot, or a
by-value `dyn` ABI), so it was left as a documented known issue rather than
patched.

## Other probes (no defect)

- `i128`/`u128` literals are now zero-extended from the 64-bit magnitude (bug
  AA fixed the sign-extension trap for magnitudes in `[2^63, 2^64)`). In the VM
  the whole module is rejected (bug X), because the register model cannot hold
  the result of any 128-bit operation.
- Structural `==`/`!=` on nested struct/array fields, non-niche optionals,
  tagged-union payloads and `?dyn`/`dyn` all agree with the reference.
- Integer division by zero traps (`llvm.trap`, exit 132) instead of returning a
  wrong value; the VM v2 path traps with `RunStatus::Trap` in step, so native
  and VM agree.
- A checked out-of-bounds index (`values[i]` with a runtime index) yields null;
  `must` on it traps (`R10003`). A `raw` index is unchecked UB and is not a
  bounds-check guarantee on either path (the VM only traps past the arena).
- `for (i in lo..hi)` is closed-closed per `docs/Zith--.md` (`0..4` iterates
  0..=4), so reading `arr[4]` from `for (i in 0..4)` is the specified behavior,
  not an off-by-one.

### AZ. VM read a borrowed `char` for-binding with an 8-byte load

`for (c in s) { if (c == 'a') { hits = hits + 1; } }` over a `[]char`/`[N]char`
counted one fewer match in the VM than native (e.g. `"aba"` -> native 2, VM 1;
`"aaa"` -> native 3, VM 1). A `for (c in s)` element binding is a borrowed
scalar lowered as `Deref(Ref(element))`. The VM's `HirUnaryOp::Deref` handler
(`src/vm/hir-to-vm.cpp`) always emitted `Op::LoadI64`, so it read 8 bytes from
a 1-byte `char` element. Only the final element (whose trailing bytes happen to
be zero) ever matched, so the count was `s.length - 1` for a run of matches.
Direct indexing (`raw s[i]`) was unaffected because that path already selects
`LoadI8` for a `char`.

Fix: the deref now picks `LoadI8` when `scalarElementSize` of the pointee is 1,
matching the index path. Regression: `test_vm_v2_borrowed_char_for_binding` in
`tests/test-vm-v2.cpp`.

### BA. VM read a slice element through a pointer as a single byte

Indexing a pointer whose pointee is a slice (`p: *[]T`, `p[i]`) yields a slice
element, which lives in memory as a 16-byte `{ptr, len}` pair. The v2
pointer-index branch (`src/vm/hir-to-vm.cpp`, the `TypeKind::Ptr` case of
`HirIndex`) had no slice-element case, so the pointee had no scalar size
(`scalarElementSize` returns 0 for a slice) and `p[i]` fell through to the
literal-index fallback that loads exactly one byte. The length half stayed
uninitialized, so `@lengthOf(p[0])` and any element read through `p[0]` were
wrong (native was correct). Repro:
`struct Pair { s: []i32 }`, `getlen(p: *[]i32): u64 { @lengthOf(raw p[0]) }`,
`getlen(&pr.s)` returned 5 natively and garbage (e.g. 100-check failed) in the
VM. The same gap broke `raw raw p[0][i]`.

Fix: the pointer-index branch now detects a slice pointee
(`state.types.kindOf(pointee) == TypeKind::Slice`), sizes the stride with
`typeSize` (16) instead of the zero scalar size, marks the result as an address,
and returns `loadSlicePair` so both halves of the `{ptr, len}` pair are read,
mirroring the array/slice index paths. Regression:
`test_vm_v2_pointer_to_slice_element_loads_pair` in `tests/test-vm-v2.cpp`
(fails before the fix with "unsupported return value in v2 lowering").

Related, still open (not fixed here): taking the address of a slice *local*
(`&s` where `s: []T` is a function-scope binding) yields the slice's data
pointer rather than a pointer to its `{ptr, len}` descriptor, because slice
locals are register-backed in the VM. A memory-backed slice (a struct field or
array element, as in the regression above) is unaffected. Fixing the local case
needs slice locals to be memory-backed, a larger change than this fix.

### BB. VM dispatched through the wrong vtable for a `?dyn` local

`var o: ?dyn Speak = c; let d: dyn Speak = must o; d.value()` returned a bogus
value in the VM (e.g. `48` for a method that should return `18`; native was
correct). A niche `?dyn T` is a memory-backed scalar slot: the slot's register
holds a pointer to the 16-byte `{data, vtable}` block, not the block inline
(`isNicheDynOptional`). `aggregateAddress` (`src/vm/hir-to-vm.cpp`) mapped a
`HirSlotLoad` to the slot's *storage* register directly, so unwrapping the
optional and copying it as a `dyn` source read the 8-byte block pointer
followed by adjacent garbage as the fat pointer: the vtable word was wrong, so
dispatch loaded the wrong function pointer. The bug also hit `?dyn` parameters
and any `must o` that flowed into an aggregate-address position.

Fix: `aggregateAddress` now returns `lowerSlotValue(...)` for a `HirSlotLoad`
whose type is a niche dyn optional, so callers get the block pointer (the real
`{data, vtable}` address). Other memory-backed scalars keep their storage
address (their value is inline) and true aggregates are unchanged, so the copy
paths for structs, arrays and non-dyn optionals are untouched. Regression:
`test_vm_v2_optional_dyn_through_slot_dispatches_correctly` in
`tests/test-vm-v2.cpp` (fails before the fix on the exit-code assertion).

### BC. An array literal of `dyn`/`opaque`/optional elements failed IR verification

`var arr: [2]dyn Speak = [c, c];` aborted native codegen with `E5001 ... Invalid
InsertValueInst operands!`. `HirLowerModern::lowerArrayLiteral`
(`src/sema/hir-lower-expr-agg.cpp`) coerced each element only through
`lowerCoerceToTarget`, which does not erase a concrete element to the fat
pointer an array-of-`dyn` element slot expects. The raw concrete aggregate
therefore landed in the `{ptr, ptr}` element slot and `CreateInsertValue`
rejected the mismatched operand. The struct-literal field path already handled
this by keying on the field's sema kind; the array path did not.

Fix: `lowerArrayLiteral` now recovers the array's sema element kind and routes a
`dyn`/`opaque`/optional element through `lowerCoerceToDyn`,
`lowerCoerceToOpaque` or `lowerCoerceToOptionalErased`, exactly as the
struct-literal path does. Regression: `test_array_of_dyn_elements_runtime` in
`tests/test-codegen.cpp` (fails before the fix on IR verification).

### BD. An array literal of plain `?T` elements stored a `[N x T]` into the tagged slot

`var arr: [3]?i32 = [10, 20, 30]; must (raw arr[0])` trapped `R10003`
("unwrapped null/None"), and `arr[2]` returned a garbage magnitude. The BC fix
routed an optional *element* through `lowerCoerceToOptionalErased`, but that
helper only erases a `dyn`/`opaque` payload: for a plain `?i32` it returns
`kInvalidHirExpr` and the element was pushed unwrapped. Codegen then stored a
`[3 x i32]` literal into the `[3 x { i32, i1 }]` slot (the `store` coerced the
aggregate), so the presence tag of element 0 read element 1's low bits (`20` ->
nonzero, but element 1's tag read element 2's bits, and element 2's tag read
past the array), giving a false `must` and garbage payloads.

Fix: `lowerArrayLiteral` now wraps a non-erased optional element with the plain
`lowerCoerceToOptional` (`Some`), mirroring the struct-literal field path, and
skips the wrap when the element is already optional. Regression:
`test_array_of_optional_elements_runtime` in `tests/test-codegen.cpp` (fails
before the fix with an R10003 trap).

### BE. A pack-spread member was never erased into a `dyn`/`opaque`/optional parameter

`total(...pair)` where `total(a: dyn Speak, b: dyn Speak)` and `pair` is a pack
of concrete values aborted native codegen with `E5001 IR verification failed`
(`Call parameter type does not match function signature!`). Every argument
coercion in the call-argument loop was guarded with `!arg.isPackMember()`, so a
spread member skipped the `dyn`/`opaque`/`?dyn` erasure entirely and the raw
concrete aggregate was passed where the fat pointer (or tagged opaque, or
optional-erased payload) was expected. The guard existed because a pack-spread
member shares one pack-typed source expression with its siblings, so
`semaTypeOfExpr(source)` reports the pack type, not the member's own type, and
the per-expression coercion lookups (`dynSourceTypes`, `opaqueSourceTypes`)
cannot recover the concrete member type.

Fix: a new shared helper `HirLowerModern::lowerEraseArgumentToParam` erases an
already-lowered argument to its parameter's `dyn`, `opaque`, or
optional-of-erased shape, taking the argument's own sema type directly so the
pack-member case bypasses the expression lookups. The old inline coercions in
`lowerCall` (`src/sema/hir-lower-call.cpp`), the `jump` argument loops
(`src/sema/hir-lower-stmt.cpp`), and the auto-collected variadic tail
(`lowerExpandedVariadicSliceTail` in `src/sema/hir-lower-expr-value.cpp`) all
route through it. The `lowerCoerceToDyn`/`lowerCoerceToOpaque`/
`lowerCoerceToOptionalErased` helpers were split into `...Concrete` variants
that take the concrete source type directly. The `?dyn` lvalue-place
optimization is threaded through the concrete variant so `var a: ?dyn T = c;
var b: ?dyn T = c; a == b` still shares one data pointer (this was a real
regression in an intermediate revision, caught by the `dyn_vtable_identity`
case of `test-stdlib-parity`). Regressions:
`test_pack_spread_dyn_arguments_runtime` and
`test_pack_spread_opaque_arguments_runtime` in `tests/test-codegen.cpp`.

### BF. `musttail` reused the caller frame and clobbered the `dyn`/`opaque` spill

`state Relay(c: Cat): i32 { jump Start(c); }` where
`state Start(x: dyn Speak)` compiled but returned a nondeterministic exit code
(observed 24, 56, 152, 248 across runs). Erasing the concrete argument builds
the `dyn` fat pointer from a spill in `Relay`'s frame
(`emitMakeDyn`/`emitMakeOpaque` hoist an alloca and store the aggregate there).
The state transition was emitted as a `musttail call tailcc`, which lets the
callee reuse the caller's frame, so `Start` clobbered the spill before reading
the data pointer. The bug is independent of the pack-spread fix and predates it:
at HEAD a concrete-to-`dyn`/`opaque` `jump` failed IR verification, and an
opaque-to-opaque `jump` already returned garbage. Dropping `musttail` globally
is not acceptable because the interpreter benchmark depends on the
constant-stack `state`/`jump` trampoline.

Fix: `CodeGenEmit::emitStateTailCall` (`src/codegen/codegen-emit-stmt.cpp`) now
analyses the emitted arguments (and the indirect callee). When an argument is,
or is built from, the address of a stack allocation in the current function, it
emits a plain `tailcc` call instead of `musttail`, keeping the frame alive. The
analysis follows stores into frame slots, so a `dyn` round-tripped through a
local is caught, while a slice or pointer parameter forwarded from an ancestor
frame keeps `musttail`. Regressions:
`test_state_jump_dyn_argument_frame_lifetime_runtime`,
`test_state_jump_dyn_local_frame_lifetime_runtime`, and
`test_state_jump_value_keeps_musttail` in `tests/test-codegen.cpp`. The
interpreter benchmark still emits `musttail` for every handler jump and stays
constant-stack.

Residual limitation: a `jump` that forwards a frame-relative value (a
`dyn`/`opaque` argument, a `[]T` view of a local array, or an auto-collected
variadic tail, whose temporary array is a frame alloca) now runs with an O(n)
stack because it can no longer be `musttail`. A value-only transition keeps the
O(1) trampoline. Before the fix these forms were either miscompiled (garbage or
wrong results) or rejected, so the trade is correctness over constant-stack for
the escaping case. Making them constant-stack again needs caller-owned result
storage (the same ownership decision as the `dyn`-return known issue), not a
codegen tweak.

### BG. Assigning a concrete value into a `dyn`/`opaque` slot stored the raw aggregate

`var d: dyn Speak = Cat { n: 1 }; d = Cat { n: 2 }; d.value()` segfaulted
(exit 139). The binding initializer erases the concrete value to a fat pointer,
but the assignment path (`coerceAssignValue` in `src/sema/hir-lower-expr-value.cpp`)
only reproduced the optional-layer wraps and never erased a bare `dyn`/`opaque`
target. The `store` therefore wrote the raw `Cat` struct into the `{ptr, ptr}`
slot, so the next `dyn` dispatch loaded the struct's first field as the vtable
pointer and jumped through it. The same defect hit `arr[i] = Cat { ... }` for a
`[N]dyn` element, `h.s = Cat { ... }` for a `dyn` struct field, and a bare
`opaque` target.

Fix: `coerceAssignValue` now routes a `dyn` target through
`lowerCoerceToDynConcrete` and an `opaque` target through
`lowerCoerceToOpaqueConcrete` after the optional handling, so an assignment
erases exactly as a binding or call argument does. Regressions:
`test_assign_concrete_to_dyn_slot_runtime`,
`test_assign_concrete_to_dyn_element_and_field_runtime`, and
`test_assign_concrete_to_opaque_slot_runtime` in `tests/test-codegen.cpp`
(each segfaults before the fix).

### BH. Assigning into a `[N]?T` element silently dropped the store

`var arr: [2]?i32 = [1, 2]; arr[0] = 50; must (raw arr[0])` returned the old
value. `inferIndex` (`src/sema/sema-index.cpp`) wraps a checked read of a
container element in `?element` (in-bounds `Some`, out-of-bounds `None`), so
reading `arr[i]` on `[N]?T` has type `??T`: the outer optional is the bounds
check and the inner is the element's own `?T`. An assignment target is instead
typed as the raw element `?T` by `prepareLValueIndexTypes`.

`lowerIndex` (`src/sema/hir-lower-expr-access.cpp`) could not tell the two
apart. It saw an `Optional` result type and took the dynamic bounds-check
branch, which emits a `MakeSome`/`MakeNone` merge and returns a `slot_load`.
`emitLValueAddr` (`src/codegen/codegen-emit-agg.cpp`) has no address for a slot
load, so it returned null and the assignment store was dropped, with no
diagnostic. The read path was fine (the double wrap is intended); only the
lvalue path broke, and only for a container whose element is itself optional.

Fix: `lowerIndex` now compares the candidate wrapper's payload against the
container's element type. When the `Optional` result is the element's own type
(not a fresh `?element` wrapper) it falls back to the plain addressable
`HirIndex`, so `arr[i] = v` and `arr[i]` reads both work. Regression:
`test_assign_into_optional_element_runtime` in `tests/test-codegen.cpp`
(constant and runtime index). Pre-existing in both the native backend and the
HIR interpreter. The interpreter's separate `?T` limitation (a plain
`var x: ?i32 = 5; must x` also fails there with "expected a pointer value") is
unrelated and not addressed here.

### BI. HIR interpreter did integer arithmetic in a signed int64, ignoring width and signedness

The HIR interpreter (`src/interp/hir-interpreter.cpp`) stored every integer in
a single signed `int64_t` register and evaluated `HirBinary`/`HirUnary` with
plain C++ `int64_t` operators. Nothing re-narrowed a result to the operand's
declared width, `Div`/`Rem`/`Shr` were always signed, and `<`/`>`/`<=`/`>=`
always compared signed. The native backend operates at the LLVM type width, so
every unsigned or narrow case diverged. Repros, each native vs interpreter:

- `u64` `18446744073709551615 / 2` gave `9223372036854775807` (255 as `i32`)
  natively and `0` in the interpreter (signed division of the all-ones pattern).
- `u64 >> 60` of the same value gave `15` natively and `-1` in the interpreter
  (arithmetic shift).
- `u32 2147483648 > 1` was `true` natively and `false` in the interpreter
  (signed comparison).
- `i32 2147483647 + 1` compared `< 0` was `true` natively and `false` in the
  interpreter (no wrap), and `u8 250 + 10` wrapped to `4` natively but stayed
  `260` in the interpreter.
- `i8` negation of `-128` stayed `-128` natively but became `128` in the
  interpreter, and `~0u8` was `255` natively but `-1` in the interpreter.

Fix: a local `normalizeIntBits` (mirroring the VM's helper) narrows a result to
the declared width and re-signs it, and `intWidthOf` resolves the width and
signedness from `HirBinary::operand_type` / `HirUnary::type` (enums through
their underlying integer). `Add`/`Sub`/`Mul`/`And`/`Or`/`Xor`/`Shl` now wrap,
`Div`/`Rem`/`Shr` branch on signedness, the comparisons branch on signedness,
and `Neg`/`BitNot` wrap. The `>>`/`<<` shift count is masked by 63 (the VM's
rule). Regression: `test_abi_exec_12_integer_width_and_signedness` in
`tests/test-abi-execution.cpp` (returns 31; each bit is one of the checks
above). Verified against the native backend on 24 probe programs.

### BJ. HIR interpreter built every optional as a scalar, so tagged optionals failed

`HirMakeSome` returned the bare payload and `HirMakeNone` returned a scalar
zero for every optional. That is only right for a niche optional (`?*T`,
`?dyn T`), whose representation is the pointer or fat pointer itself. A tagged
optional (`?i32`, `?char`, an optional struct field) is a `{payload, tag}`
aggregate in both native codegen and the VM, so the interpreter's scalar was
read as if it were a struct: `var x: ?i32 = 5; must x` failed with "expected a
pointer value", `x is null` failed, and `must h.x` on an optional field failed.

Fix: `HirMakeSome`/`HirMakeNone` branch on a new `isNicheOptional` helper. A
tagged optional now materializes an aggregate object with `{payload, tag}` and
tag `1`/`0`, matching the native `CreateInsertValue` layout. Regression:
`test_abi_exec_13_optional_representation` in `tests/test-abi-execution.cpp`
(returns 26; covers `must`, `is null` on both states, an optional field and an
optional function return). Verified against the native backend.

### BK. HIR interpreter had no floating-point arithmetic or casts

`HirBinary` rejected any operand whose kind was not `Int` (the error names
"operand kinds 1 and 1"), so every float `+`/`-`/`*`/`/` and ordered
comparison failed under the interpreter while the native backend ran them:
`(3.5 + 2.0) as i32` returned 1 with "cannot evaluate binary expression".
`HirCast` also returned its operand unchanged, so `f64 -> i32` kept the double
register instead of truncating, and `int -> float` never widened. A unary
`-` on a float was likewise routed through the integer negation path.

Fix: a float branch in `HirBinary` computes in the double register for
`Add`/`Sub`/`Mul`/`Div`/`Rem` and compares with the ordered operators
(`std::fabs(l - r) == 0.0` for `==`/`!=`, matching native's ordered `fcmp`),
`HirCast` converts between the int64 and double registers (truncating toward
zero and re-narrowing the integer target), and a float `Neg` flips the sign
directly. Regression: `test_abi_exec_14_float_arithmetic_and_casts` in
`tests/test-abi-execution.cpp` (returns 517102). Verified against the native
backend on ten float probes.

### BL. HIR interpreter rejected `==`/`!=` on aggregates, bool, char and enum

The interpreter's `HirBinary` path only accepted two `Int` operands (and a
special pointer-vs-zero case), so equality on any other value kind was rejected
with "cannot evaluate binary expression ... operand kinds 4 and 4": a `struct`
comparison, an array comparison, a tagged `?T` comparison, and even a plain
`bool == bool` or `char == char`. The native backend compares all of them
(structs and arrays structurally, optionals by tag+payload, scalars by value).

Fix: a new `structuralEquals` compares two runtime values recursively
(aggregates by matching field count and every field, strings by contents,
floats with the ordered rule, scalars and pointers by identity). `HirBinary`
routes any non-integer `Eq`/`Ne` through it. Regression:
`test_abi_exec_15_structural_equality` in `tests/test-abi-execution.cpp`
(returns 0; each `if` would add a bit on a mismatch). Verified against the
native backend.

### BM. HIR interpreter addressed a slice element through the whole backing aggregate

`for (v in s)` over a slice (`[]i32`, `[]P`) lowered the binding as an alias of
the element: the body read `v` through `Deref(Ref(s[i]))`. The interpreter's
`addressOf` for a slice index built a bare `Ptr{object = backing, offset = i}`,
and `readPointer` returned the *entire* backing aggregate for an aggregate
object, ignoring `offset`. So `v` bound the whole `[]i32` backing (an Aggregate
value) instead of the element, and `total = total + v` failed with "cannot
evaluate binary expression ... operand kinds 0 and 4". The array case already
returned a direct cell pointer, which is why `for (v in arr)` and a manual
`raw s[i]` loop worked while `for (v in s)` did not.

Fix: for an aggregate-backed slice, `addressOf` now returns
`pointerToCell(fields[offset + i])` (via `object.cell` or `object.object`),
matching the array path; the non-aggregate (byte-backed) slice keeps the
`Ptr{object, offset}` form. Regression: `test_abi_exec_16_for_in_slice_elements`
in `tests/test-abi-execution.cpp` (returns 48; sums a `[]i32` and a `[]P`).
Verified against native and the VM.

### BN. HIR interpreter could not read a slice length, so checked slicing failed

The checked sub-slice (`must s[1..4]`) and checked index (`s[i]` as `?T`)
lowerings read the container length through `HirField{slice, 1}` (the `{ptr,
len}` slice layout). `addressOf` only handled fields of an `Aggregate` base, so
the length read on a `Slice` value failed with "HIR interpreter expected a
pointer value". Any `must sub[i]`, `sub[i]` on a sliced slice, or `s[i] as ?T`
on a slice diverged (native ran, interpreter errored).

Fix: `addressOf` models a slice's `{ptr, len}` fields (index 0 the data
pointer, index 1 the length) as a one-field temporary, so the checked path can
read the length and the payload. Regression:
`test_abi_exec_17_checked_slice_and_index` in `tests/test-abi-execution.cpp`
(returns 9; checked sub-slice plus a checked index). Verified against native
and the VM.

### BO. HIR interpreter read past the type table on a synthesized `And`/`Or`

`intWidthOf` (added for BI) called `types_.lookup(type)` unconditionally.
`TypeIntern::lookup` indexes the type table without a bounds check, and the
range-for lowering emits the bounds conjunction (`counter >= lo && counter
<= hi`) as a `HirBinary` with `operand_type = kInvalidType`. The interpreter's
`HirBinary` integer path called `intWidthOf(kInvalidType)`, read
`types_[kInvalidType]` (index `~0u`) and crashed with an AddressSanitizer
heap-buffer-overflow (`zithc --interpreted run` on any `for (i in lo..hi)`,
exit 11). Native and the VM ran the same program fine. A program that had only
ever used a range for-in therefore looked like an interpreter limitation but
was a memory error.

Fix: `intWidthOf` and `isNicheOptional` now gate on `types_.kindOf` (which
bounds-checks) before the unguarded `lookup`, so a missing type falls back to
the int64 default instead of reading out of bounds. Regression:
`test_abi_exec_20_range_for_in` in `tests/test-abi-execution.cpp`
(returns 10). Verified under ASan+UBSan and against native and the VM.

### BP. HIR interpreter could not load a module-scoped `const`

`HirGlobalConstLoad` was unhandled, so any reference to a top-level `const`
(`const N: i32 = 42; ... return N;`) failed with "does not support expression
kind 29" while native read the global. `const` covers scalars, `bool`, `char`,
structs and arrays. The VM v2 lowering has the same gap ("unsupported HIR
expression kind 29 in v2 lowering").

Fix: the interpreter indexes every `HirGlobalConst` initializer by its interned
name in the constructor and evaluates it on demand, cloning an aggregate so a
caller cannot mutate the shared constant. Regression:
`test_abi_exec_18_global_const` in `tests/test-abi-execution.cpp` (returns 21).
The VM gap is left open and recorded here; native and the interpreter now
agree.

### BQ. HIR interpreter reported a runtime trap as an unsupported terminator

A `HirRuntimePanic` terminator (`must` on null, an unchecked bounds failure)
was not recognised, so `var x: ?i32 = null; return must x;` failed with
"unsupported terminator" instead of the runtime trap the program actually
performed. Native `llvm.trap`s (exit 132) and the VM reports `R10003`.

Fix: a new `HirInterpStatus::Trap` carries the trap; the terminator (and a
panic reached as a plain expression) sets it with the VM's message text
(`R10003: optional value is null`, otherwise `R<code>`), and the CLI flushes
any output printed before the trap. Regression:
`test_abi_exec_19_runtime_panic` in `tests/test-abi-execution.cpp`. Verified
against the VM's message and native's trap.

### BR. HIR interpreter did not run `defer` blocks

`HirCleanup` (a lowered `defer { ... }`) was unhandled, so any function with a
`defer` failed with "does not support expression kind 28" while native ran the
deferred body. Fix: the interpreter evaluates each queued cleanup expression
for its side effects and returns the last value, matching `emitCleanup`.
Regression: `test_abi_exec_21_defer` in `tests/test-abi-execution.cpp`
(returns 33). Verified against native on single, multiple, block-scoped and
loop-body deferrals.

### BS. HIR interpreter did not run `state` transfers, `opaque`, `|>` and `@canonicalType`

Four more HIR kinds the interpreter's `eval` never handled, each of which
native and (for three of them) the VM already executed. Every one was a
"does not support expression kind N" failure on a program the native backend
ran:

- `HirStateTailCall` (a `jump State(args)` / `dock` terminator). The
  interpreter's terminator dispatch only knew `HirRet`, `HirJump`, `HirBranch`
  and `HirRuntimePanic`, so any `state` transfer failed with "unsupported
  terminator". Fix: evaluate the tail call's `HirCall` payload and return its
  value, matching native's `musttail` call plus `ret` and the VM's tail-call
  instruction. The shared `runCall` helper now backs both `HirCall` and the
  state transfer.
- `HirMakeOpaque`, `HirOpaqueCheck`, `HirOpaqueCast`. Bare `opaque` is a
  `{ data_ptr, tag }` aggregate: `T as opaque` erases the payload into a fresh
  object and stores the type id, `h is T` compares the tag, `h as T` (guarded)
  reloads the payload, and `as raw opaque` returns the pointer. The interpreter
  now models all four, matching `emitMakeOpaque`/`emitOpaqueCheck`/
  `emitOpaqueCast` and the VM's `lowerMakeOpaque`/`lowerOpaqueCheck`/
  `lowerOpaqueCast`.
- `HirPipe`/`HirPipeCurrent` (the `|>` and `do` stages). The source is already
  materialized into a slot, so the interpreter evaluates the stage for its
  effects and either keeps the stage value (`|>`) or reloads the source slot
  (`do`/`also`), matching `emitExpr`'s `HirPipe` branch.
- `HirCanonicalType` (`@canonicalType(T)`). The interpreter keeps the low word
  of the 128-bit canonical id, consistent with how it already truncates any
  other `u128` value to its single 64-bit register.

Regressions: `test_abi_exec_22_state_tail_call`, `test_abi_exec_23_opaque_roundtrip`,
`test_abi_exec_25_canonical_type` and `test_abi_exec_26_pipe_do` in
`tests/test-abi-execution.cpp`. Verified against native on the `examples/`
state, opaque and pipeline programs. The VM still lacks the global-const store
(BP) and the `u128`/variadic-print subsets, so `@canonicalType` and formatted
`println` remain interpreter-only among the two non-native engines.

### BT. HIR interpreter bounds-checked `raw` indexes that native and the VM do not

`raw s[i]` is the unchecked index form: the VM lowers it with the bounds bit
clear (`IndexLoad` bit 2) and native emits no guard. The interpreter still
tested `itemIndex >= object.length` for every slice index, so a `raw` read at
the length boundary (the string NUL terminator) failed with "slice index is out
of bounds" on programs native and the VM ran. This surfaced through the stdlib
`println(msg, values)` path, whose `writeBuffer` reads `raw msg[index + 1]`
behind an `index + 1 < length` guard, so `println("abcd#", 42)` failed under
`--interpreted` only.

Fix: a `HirIndex` with `HirSafetyMode::Raw` skips the length check, and an
out-of-range raw read of a string/slice backing store returns the byte past the
logical extent, which the interpreter models as the terminator `0` (it has no
raw memory there). Regression: `test_abi_exec_24_raw_index_boundary` in
`tests/test-abi-execution.cpp`. Verified against native and the VM on
`println` with a placeholder value.

### BU. HIR interpreter rejected a raw `printf` boundary call

`raw printf("bucket=%d\n", x)` calls libc `printf` across the external C
boundary. Native links the real symbol and the VM renders the same
`%d`/`%u`/`%s`/`%%` subset, but `runExtern` had no `printf` handler, so
`examples/styles-c.zithm` failed under `--interpreted` with "does not support
extern 'printf'" while native and the VM both printed `bucket=1`.

Fix: a minimal `printf` renderer in `HirInterpreter::runExtern` over the same
`%d`/`%u`/`%s`/`%%` subset the VM supports, returning the rendered byte count
like libc. Regression: `test_abi_exec_27_printf` in
`tests/test-abi-execution.cpp`. Verified against native and the VM on
`examples/styles-c.zithm` and a varargs `extern fn printf(format: *char, ...)`
declaration.

### BV. Function values failed in the interpreter and the VM

A named function used as a first-class value rather than called directly
(`let f: fn(i32): i32 = dbl; f(21)`, passing `f` to a `fn(): R` parameter, a
function literal `fn (x): R { ... }`, or a `fn(...)` struct field) lowers
natively: `emitVar` (`src/codegen/codegen-emit-expr.cpp`) resolves the HIR
`HirVar`'s linkage name to the module function and hands back its address,
which the indirect-call path invokes. Both non-native engines failed.
`examples/function-values-simple.zithm` (native 14) and
`examples/function-values-advanced.zithm` (native 31) exited 1 under
`--interpreted` ("failed evaluating expression 8 (kind 4)") and under
`--virtual-machine` ("unsupported HIR variable in v2 lowering"). The previous
note recorded only the VM half of this gap.

Fix (interpreter): `Value` gains a `Fn` kind carrying a `HirFunctionId`. `eval`
of an unresolved `HirVar` resolves a module function by linkage name to a `Fn`
value, and `runCall` dispatches an indirect callee (`resolved_fn` invalid) by
evaluating it to a `Fn` value. Regression: `test_abi_exec_28_function_value` in
`tests/test-abi-execution.cpp` (returns 55).

Fix (VM): `valueTypeOf` maps `Fn` to `ValueType::FnRef` and `layoutSize` treats
a `Fn` field as pointer-sized. `lowerOperand` of an unresolved `HirVar` emits
`LoadFnRef` for the reachable function index, and `lowerCall` lowers an
indirect callee (`resolved_fn` invalid, `fn_type` set) to `CallRangeFnRef` over
the function-table index. Regressions: `test_runtime_function_value_indirect_call`,
`test_runtime_function_value_higher_order`,
`test_runtime_function_value_struct_field`, `test_runtime_function_value_literal`
in `tests/test-vm-v2-gaps.cpp`. Verified all three engines agree on the four
function-value shapes.
