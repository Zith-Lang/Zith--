# VM v2 State

Short operational pointer for the VM v2 runtime. The contract and signed
promises `VMV2-01` through `VMV2-06` are owned by `docs/plans/vm-v2.md` and
`docs/adr/0021-vm-v2-portable-execution.md`. This note keeps only the facts
that are easy to get wrong when editing that plan.

## Runtime Selection

- VM v2 (`src/vm/`) is the typed execution IR and portable C++ VM. It is
  compiled into `zithcLib` and selected for WASM execution after HIR lowering.
- `zithc run` selects VM v2 when `--virtual-machine` is passed on any build, and
  automatically when the build has no LLVM (`ZITH_HAS_LLVM` off) or targets
  WASM. A native LLVM build without the flag keeps the link-and-exec path.
- `--interpreted` always selects the HIR interpreter explicitly, independent of
  the VM selection.
- With `-DZITH_BUILD_VM=OFF` the slice is absent and `--virtual-machine` reports
  "this build excludes the VM v2 slice" instead of linking.
- Cache hydration does not restore `decl_id`, so `vm::lowerModule` treats a
  function as user code whenever `blocks` is non-empty. Do not reintroduce a
  `decl_id` guard there, it drops hydrated `main` on a warm cache.
- Execution IR v1 (`src/ir/` + `src/interp/`) is archived under
  `archive/execution-ir-v1/` and is not in the active tree.

## Durable Decisions

- VM v2 is linear and typed, not SSA, with no optimizer in the first shape.
- Aggregates are address-backed in the lowering: struct and pack values live in
  linear memory and their slot register holds the guest address. Struct
  literals allocate and store fields, `HirAssign` between aggregates is a
  `MemCopy`, and a struct-returning function takes a hidden result pointer as
  register 0 (see `Function::returnsAggregate`). The caller allocates the result
  slot and reads it back, so an aggregate-returning callee's `Ret` value is
  unused. Optionals (niche pointer and presence-flag layouts) and tagged or raw
  unions lower through VM v2 and are covered by `test-vm-v2-gaps`; an unhandled
  HIR node still fails the lowering instead of silently dropping a store or
  return.
- Scalar locals are memory-backed too, so `&x` is a real address and a write
  through the resulting pointer is visible to later reads of `x`. A scalar slot
  register holds the storage address; `HirSlotLoad` emits a load, `HirSlotStore`
  emits a store, and `HirSlotAddr`/`HirUnary(Ref)` yield the address directly.
  Arrays are memory-backed too (like aggregates), so a by-value binding copies
  the elements instead of aliasing the source base pointer; an array slot
  register holds its own storage address, and `lowerSlotValue`/`lowerSlotStore`
  copy the elements through `copyBytes`. Slices keep their two-register
  `{ptr, len}` value and are the only value kind that stays register-backed; an
  array is still pointer-valued, so dereferencing a `*[N]T` yields the base
  pointer and indexing it reads the storage. An array field of a struct is laid
  out inline and copied by `MemCopy` like any other address-valued field.
  Storage for every memory-backed slot is reserved once in a function prologue
  (not at the HIR `slot_alloca` site), so a slot declared inside a loop does not
  allocate on every iteration. A zero-sized slot (an empty array, or a struct
  whose only field is one) allocates a minimum of one byte so it still has a
  distinct, non-null address, while `layoutSize` keeps `@sizeOf([0]T) = 0` to
  match native.
- A function that returns a slice by value carries the fat pointer in two
  registers: `Function::returnsSlice` marks it, the pointer half is the result
  register, and the length half is the next register. A call site reserves both
  registers, and the slice `HirField` case reads the length half (index 1) back
  as a `Move` of `base+1` instead of going through `FieldPtr`, because a slice
  is a register pair and not memory-backed. `@lengthOf`, `slice.length`, and
  bounds checks all read the length through that field. The `Op::Ret` handler
  propagates the second half through `FunctionReturn::hasAux`/`aux`, and every
  call handler forwards it to the caller. `test-vm-v2` covers it in
  `test_vm_v2_slice_return_by_value`; `vir-cache` bumps the schema to v2 to
  serialize the flag.
- Indexing a `*T` pointer with a runtime index lowers to `IndexLoad` with the
  raw bit (2) set and the element size taken from the pointee, so `p[i]` reads
  `elementSize` bytes at `p + i*elementSize`. This is separate from slice
  indexing, which carries its own length. Covered by
  `test_vm_v2_pointer_dynamic_index`.
- `==`/`!=` on a struct, array, optional, union, `dyn`, or `opaque` compares
  contents, not the register operands. Because an aggregate's register holds a
  guest address, comparing the registers directly compared two distinct
  allocations and returned false for equal contents (a silent native/VM
  divergence). `lowerOperand`'s `HirBinary` case now detects a pointer-valued
  operand and lowers `Eq`/`Ne` through `emitAggregateEquality`: structs/packs and
  arrays walk every field/element, an optional compares its payload plus its
  1-byte presence flag, floats use the ordered compare, and `dyn`/`opaque`/union
  storage is compared byte-wise. This mirrors native `emitStructuralEquality`.
  Covered by `test_vm_v2_aggregate_equality_compares_contents`,
  `test_vm_v2_optional_equality_compares_payload_and_tag`, and the
  `aggregate_equality_compares_contents` parity case; `kVmSemanticVersion` is
  bumped so cached modules re-lower.
- A `?[N]T` optional payload is copied by value, not stored as a scalar word.
  An array's register holds its element base pointer, so `lowerMakeSome` must
  copy `inner_size` bytes into the payload slot like any other pointer-valued
  inner. Storing the pointer left the slot holding an address and `must` read
  garbage back (native `3`, VM `48` for a `?[2]i32` sum). Fixed by widening the
  copy branch from `isAggregateType` to `isPointerValued`, which includes Array.
  Covered by `test_vm_v2_optional_equality_compares_payload_and_tag`'s
  `optional-array-payload`/`optional-array-payload-equality` cases and the
  `optional_array_payload_roundtrip` parity case; `kVmSemanticVersion` is 5.
- `fn` and `extern fn` are typed references indexed into a module table, not
  raw C function pointers.
- Allocators stay above VM primitives (`AllocBytes`/`MallocBytes`/`malloc`).
- Each VM function frame restores its `AllocBytes` watermark on return or trap.
  Nested frames preserve caller scratch, and the global heap watermark keeps
  `MallocBytes` allocations alive across frame exits.
- The WASM playground exposes structured JSON diagnostics through
  `zith_last_diagnostics_json_ptr/len`. Compiler diagnostics include severity,
  message, code, and byte-offset span. Runtime and ABI errors include severity
  and message while the existing numeric status codes remain stable.
- The playground implements the compile-once HIR artifact cache. The host calls
  `zith_compile_hir` once, replays with `zith_execute_cached`, and can persist a
  blob and reload it with `zith_restore_cached`. Entries are keyed by source
  bytes plus the stdlib pack fingerprint, and a cache miss or stale blob is
  reported through the diagnostics channel instead of recompiling silently.
- The FFI subset is validated and data-driven in `kValidatedExterns`
  (`src/vm/vm-v2.cpp`): `puts`, `putchar`, `write_stdout`, `malloc`, `calloc`,
  `free`, `realloc`, `snprintf` (`%u`, `%d`, `%g`), the `printf` variadic
  surface, `strlen`, `memcpy`, `strncmp`, `strcpy`, `strcat`, `strcmp`,
  `memcmp`, and `getchar`. Unsupported externs trap with a message naming the
  missing extern. `getchar` returns -1 because the playground has no stdin.
  The name allow-list in `src/vm/hir-to-vm.cpp` (`lowerCall`) must list every
  validated extern, or lowering rejects the call before dispatch. `strcpy`,
  `strcat`, `strcmp`, and `memcmp` were added so `soon/string` lowers on v2.
- A `HirRuntimePanic` lowers to one of two terminators: the dedicated
  `Op::NullDeref` for the optional-extraction code `R10003`, and the generic
  `Op::Panic` for every other `R10001+` code, whose `imm` carries the code. The
  runtime maps `Op::Panic` to `state.message = "R<imm>"` and a trap, so
  `@assert(false)`/`@check(false)` outside a test report `R10004`. A code that
  does not fit the 16-bit immediate fails the lowering. `Op::Panic` was
  appended last so existing op byte values stay stable; an older VIR reader
  rejects it (`op > Op::Panic` bound) and re-lowers instead of misreading.
  `Op::NumericCast` is now the last opcode (after `Panic`); the reader bound is
  `op > Op::LoadNullDyn` (raised when `Op::LoadVtable`/`Op::LoadNullDyn` were
  appended after `Op::NumericCast` for the shared-vtable fix below).
- Numeric correctness in the lowering (three fixes that made VM output diverge
  from native code, all covered by `tests/test-vm-v2.cpp`):
  - Integer literals above 65535 used to be truncated to their low 16 bits
    because `lowerLiteral` packed `lit.i` into `LoadConstI32`'s 16-bit `imm`.
    Values that fit stay on `LoadConstI32`; larger ones route through the i64
    constant pool (`LoadConstI64FromPool`). Do not cast a literal into the
    `imm` field without the fit check.
  - `Div`/`Rem`/`Shr` and the ordered comparisons used signed semantics on the
    int64 register, so `u64`/`u32` values above 2^63 were wrong. The lowering
    sets bit 0 of the instruction's `e` field (`isUnsignedIntType`) and the VM
    reinterprets the bits. `Add`/`Sub`/`Mul`/`And`/`Or`/`Xor` are bit-identical
    either way and need no flag. The `e` field is free for these ops; `Eq`/`Ne`
    ignore it.
  - `HirCast` used to be a no-op, so a representation-changing `as`
    (int<->float, or any width/signedness change) reinterpreted the bits
    (`3.9 as i32` kept the f64 pattern, `300 as u8` stayed 300). It now emits
    `Op::NumericCast`, whose `imm`/`d` are packed source/destination
    descriptors (`width_bits | signed<<8 | float<<9`, from `castDescriptor`).
    Every float is stored as an f64 bit pattern regardless of declared width
    (`valueTypeOf` maps F32/F64 to `ValueType::F64`), so float<->float is
    identity and int->float / float->int go through `double`.
  - Narrow integer *arithmetic* wraps to the declared width, matching native:
    `i8` 100*100 -> -56, `i16` 32767+1 -> -32768, `i32` 65536*65536 -> 0. Bits
    1-2 of `e` carry a width class (`widthClassOf`) that the VM applies to the
    Add/Sub/Mul/Shl result (`wrapArithResult`). 64-bit results use class 0 (no
    mask). Div/Rem need no mask (quotient is already in range; the one overflow
    case is signed MIN/-1, which traps).
  - `@sizeOf`/`@alignOf`/`@offsetOf` used to fall through to
    `return kUnassignedReg` without failing, so the store was silently dropped
    and the target held garbage. They now emit a compile-time constant from the
    VM's own layout (`typeSize`/`layoutSize`/`fieldByteOffset`) via
    `emitI64ConstantInto`, the same model `FieldPtr` offsets use, so a buffer
    sized with `@sizeOf` and then indexed stays self-consistent. Note the VM
    stores every scalar in an 8-byte slot, so `@sizeOf(i32)` is 8 in the VM
    while native ABI is 4; that is a VM memory-model property, not a
    miscompile. The same model makes `@sizeOf(?i64)` 9 in the VM (payload 8 +
    tag 1, no round-up to the align-8) where native is 16, and `@alignOf(i32)`
    8 where native is 4. These are layout-query value differences only, not
    miscompiles: the VM is byte-addressed with no alignment requirement, and a
    non-niche optional has no array stride (`scalarElementSize` returns 0, so an
    array/aggregate of them is rejected loudly rather than misindexed).
    `LengthOf`/`PtrOf` on an unsupported operand still return `kUnassignedReg`.
- `realloc` preserves live allocation contents through the allocator's block
  tracking.
- A `dyn` vtable slot always passes the receiver as a data pointer, so a
  concrete method whose `self` is a by-value scalar needs an adapter that loads
  the value back from that pointer. The adapter eligibility check in
  `lowerModule` (`src/vm/hir-to-vm.cpp`) originally listed only `Slice`, `Bool`,
  `Int`, and `Float`; `Char` and `Enum` are also narrow by-value scalars, so
  without an adapter the concrete `char`/`enum` method received the data
  pointer's low byte (`'A'` = 65 became 32, an enum discriminant collapsed to
  0). `Char`/`Enum` are now in the list, mirroring native `emitVtables`'s
  `default:` branch that loads the by-value receiver from the slot. Covered by
  `test_vm_v2_dyn_by_value_char_and_enum_receiver` and the
  `dyn_char_receiver_value`/`dyn_enum_receiver_value` parity cases;
  `kVmSemanticVersion` is 6.
- An array's register holds its element base pointer, so an array is
  address-valued like an aggregate. The by-value return ABI used only
  `isAggregateType`, which excludes arrays, so an array-returning function
  skipped the caller-owned result slot and handed back a pointer into its own
  frame (reclaimed on return) or aliased its argument. Native copies the array
  by value. The return ABI now keys on `isPointerValued` (aggregates **and**
  arrays) at every decision site: `prepareFunctionRegisters` reserves the hidden
  result register, the caller allocates and passes the result slot, the callee
  `Ret` copies into it, the dyn-adapter eligibility check excludes by-value
  array returns, and `lowerDynCall` rejects an array result like an aggregate.
  Covered by `test_vm_v2_array_return_copies_by_value` and the
  `array_return_by_value` parity case; `kVmSemanticVersion` is 7.
- Arrays are now memory-backed slots like aggregates, so a by-value binding
  (`var b: [3]i32 = a;`) and a later assignment (`b = a`) copy the elements
  instead of moving the source base pointer into the destination slot. Before
  this, writing one array was visible through the other (native copies). The
  classification `isMemorySlotType` now includes `isPointerValued` (aggregates
  and arrays); the prologue allocates a fresh slot per array binding and
  `lowerSlotStore` copies through `copyBytes`, exactly like the struct path. A
  zero-sized slot allocates one byte (distinct non-null address) while
  `layoutSize` keeps `@sizeOf([0]T) = 0`. Because the array now lives in its own
  slot, a `raw` out-of-bounds index is plain UB (the VM only traps past the
  arena), so the `must`-checked index is the VM's out-of-bounds guarantee.
  Covered by `test_vm_v2_array_binding_copies_by_value` and the
  `array_binding_by_value` parity case; `kVmSemanticVersion` is 8.
- A slice is a `{ptr, len}` register pair but is not address-backed, so its
  `==`/`!=` fell through to the scalar comparison and compared only the pointer
  register: two slices over the same buffer with different lengths compared
  equal (native compares both halves). A dedicated slice branch in `lowerBinary`
  now compares the pointer halves and the length halves. The same omission made
  a slice-typed struct field (`lowerStructLiteral`/`HirField`) and a `?[]T`
  payload (`lowerMakeSome`) move only the pointer half, so `@lengthOf` and
  slice-field equality read garbage; all three paths now move the full pair.
  Covered by the `slice_equality_compares_length`, `slice_struct_field_roundtrip`
  and `optional_slice_payload_roundtrip` parity cases; `kVmSemanticVersion` is 9.
- The register model is 64-bit, so a `u128`/`i128` value whose computation
  exceeds 64 bits silently wrapped while native computed the full width. There
  is no 128-bit register or layout in v2, so a module-level reachability scan
  (`moduleUsesWideInt`) now rejects any reachable function whose signature or
  any expression's recorded type mentions a 128-bit integer or float, directly
  or nested in a struct/pack/union/array/slice/optional/enum/alias/nominal, and
  `lowerModule` fails loudly with status 5 instead of miscompiling. Covered by
  `test_vm_v2_rejects_128_bit_integers` and the `wide_integer_rejected` parity
  case. The scan walks the whole expression graph rather than only top-level
  block instructions, so a layout query like `@sizeOf(u128)` is seen even though
  its *result* type is `u64` and the queried type lives in the intrinsic node;
  `@sizeOf(u128)` used to lower (VM reported 8 where native reports 16) and is
  now rejected too. Covered by the `wide-sizeof`/`wide-sizeof-struct` cases and
  the `wide_integer_layout_query_rejected` parity case; `kVmSemanticVersion`
  is 11.
- A state `jump S(...)` is a tail transfer: the outgoing frame's arena watermark
  is reset before the target runs. A by-value aggregate or array argument is a
  guest pointer into that frame (the aggregate ABI passes a base pointer that
  the callee's prologue `MemCopy`s), so the target read the argument from freed
  storage (native copies it and returns the right value). `lowerCall` now
  rejects a tail transfer whose callee has any by-value aggregate or array
  parameter, with status 5. A `dock` (non-tail) and a slice argument are
  unaffected: the caller's frame stays live, and a slice `{ptr, len}` points
  into caller-owned storage. Covered by
  `test_vm_v2_rejects_state_tail_transfer_with_aggregate_argument` and the
  `state_tail_transfer_aggregate_argument_rejected` parity case;
  `kVmSemanticVersion` is 12.
- A `dyn` value's vtable pointer is a shared module-level block, and `?dyn T`
  is a niche optional. `Module::vtableSlots` holds one entry per HIR vtable
  (trait + impl); `runMain` materializes one linear-memory block per entry below
  all frames and restores `moduleConstantsWatermark` after `runFunction`
  returns, so the arena-watermark invariant above still holds. `MakeDyn` stores
  that stable address via `Op::LoadVtable` instead of a fresh per-`MakeDyn`
  copy, so two `dyn` values built from the same object compare equal like
  native's shared vtable global. A `?dyn T` `None` uses `Op::LoadNullDyn` (a
  shared all-zero 16-byte fat pointer = native's null data pointer); `?*T` keeps
  the `-1` pointer sentinel. The VM's `isNicheOptional` treats `?dyn T` as a
  niche like native `CodeGenType::lower` (`layoutSize` 16/align 8), and
  `?dyn ==`/`!=` byte-compares the 16-byte block. `kVirSchemaVersion` is 3
  (vtable table added to the cached layout) and `kVmSemanticVersion` is 13 (a
  v12 cache materialized per-`MakeDyn` vtables and must re-lower). Covered by
  `optional_dyn_niche_present_and_absent`,
  `optional_dyn_niche_sizeof_and_roundtrip` and `dyn_vtable_identity_equality`
  in `tests/test-stdlib-parity.cpp`.
- `tests/test-stdlib-parity.cpp` runs stdlib programs through both `zithc` and
  the VM v2 path and diffs stdout plus exit code. A status-5-only divergence is
  allowed only with a documented reason in the case table, so silent output
  drift fails the suite. `vm::lowerModule` rejects a `println`/`print` call
  whose literal message has format placeholders and carries variadic values,
  instead of forwarding only the literal to `puts`/`write_stdout`.

## Quick Checks

- `ctest --test-dir build -R vm-v2 --output-on-failure`
- `ctest --test-dir build -R parity --output-on-failure`
- `ctest --test-dir build -R test-abi-execution --output-on-failure`
- `src/vm/typed-ir.hpp` for the opcodes and register model.
- `memory/execution-ir-drawing.md` for the archived v1 contract status.
