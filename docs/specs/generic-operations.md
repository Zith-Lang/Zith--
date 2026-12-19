# Generic Operations

Status: draft

Generic operations are the low-level instruction set of Zith. They give a
program direct control over movement, arithmetic, comparison, control flow, and
machine state without spelling target assembly. The compiler owns the generic
core, the backend assigns registers and orders the result, and a target supplies
the specific contract through overloads. This is a full-Zith surface. It does
not change Zith--, which keeps its current raw-call contract.

## 1. Register bindings

`$` is reserved globally. It never appears in an ordinary identifier, in any
position, and it always means a register binding.

A register binding is introduced with the `$` sigil. The backend materializes
its value in a register that the backend allocates. The sigil never pins a
physical register, so the backend may spill.

- `let $r = ...` binds a value once. It is an SSA value, not a place, and it
  cannot be the destination of a place-writing operation.
- `var $r = ...` binds a reassignable place over one name. A place-writing
  operation writes it.

Reading a `var $r` in operand position loads the place implicitly. Reading a
`let $r` yields the value directly, with no load. Only a write is explicit.

## 2. Operations

An operation is `@`-prefixed and takes parenthesized operands, such as
`@mov($r, x)` and `@add($a, 1)`. The `@` prefix keeps one grammar for every
intrinsic and macro call, so an operation adds no parsing rule of its own.

A value-producing operation is an expression and may appear inside `let $r = ...`.
A place-writing operation is a statement and has no result. Every operation
declares which of the two it is.

The type of an operation result is inferred from the operand that determines it.
When no operand determines the type, the binding annotates it, as in
`let $r: i64 = @readAt(...)`. Annotation is required exactly when no operand
determines the type.

The generic core is built into the compiler. It covers movement and memory
(`@mov`, `@load`, `@store`, `@readAt`, `@writeAt`), arithmetic and logic
(`@add`, `@sub`, `@mul`, `@div`, `@and`, `@or`, `@xor`, `@shl`, `@shr`, `@not`),
comparison (`@cmp`, `@eq`, `@lt`), and control (`@jmp`, `@br`, `@call`, `@ret`).
Target specifics arrive as overloads, not as new core operations.

## 3. Effects

An operation carries two effect axes, and they stay separate.

- Operand effects describe what the operation does to its operands: `pure`,
  `mutates`, or `consumes`. This is where NRA reasoning applies.
- Machine effects describe what a call-like operation does to machine state:
  its clobber set, its memory effect (`reads_memory` or `writes_memory`), and
  `noreturn`. Clobber is one field of this axis, not the axis itself.

An operation that is not call-like has no machine effects. A call-like
operation is never `pure` on the machine axis. For a call-like operation, `pure`
means only that it does not mutate its operands.

## 4. Target overloads

A target-specific operation is declared as an overload in a Zith file whose
name carries the `.ops` suffix before the platform variant, such as
`mov.ops.<arch>.<os>.zithm`. A file without `.ops` stays an ordinary module, so
an overload never captures a normal import.

Overload resolution reuses the platform import mechanism. The resolver checks
the variants in the order `arch.os`, then `arch`, then `os`, then the generic
file, against the active compilation target.

An overload is written as a normal Zith declaration with a contract
annotation. It declares, in machine-readable form:

- the type of each operand and of the result;
- operand effects (`pure`, `mutates`, `consumes`);
- machine effects, when it is call-like: the clobber set, the memory effect,
  and `noreturn`;
- the emulation state: `exact`, `emulates_as X`, or `not_emulable`.

An overload that omits its clobber set is rejected. The compiler never assumes
an empty clobber, because a missing clobber is a silent miscompile.

## 5. Portability and build policy

Every operation sits at one of three portability levels:

- generic, portable to every target;
- emulable, portable but slower on some targets;
- target-specific, an error when the target does not match.

Emulation is declared per operation, never per width. Two `n`-bit vectors do not
compose into one `2n`-bit vector in general, because shuffles across the split,
reductions, saturation, and floating-point rounding do not compose. An operation
that cannot be emulated is marked `not_emulable`, so the build can reject it
before code generation.

The build selects a policy of `exact`, `emulate`, or `error`. The default is
`error`. The policy lives in `ZithProject.toml` under a `[target]` section, with
`triple`, `extensions`, and `emulation` as sibling keys. An overload may
override the policy for itself.

## 6. Safety levels

Generic operations are `trust` by default. Syscalls and the more alarming
hardware operations are `hazard`. The level is declared with the overload, and
the compiler enforces the opt-in that each level requires.

## 7. Ghost arguments

A function declares the globals it reads and writes in its signature, as in
`fn update(): Unit uses: read Config, write State`. A declared global is a ghost
argument: a caller does not pass it as an ordinary argument, but analysis treats
it as an ordinary input. Ghost arguments never appear in the ABI.

## 8. Supersession

This surface replaces the `unsafe asm { template, inputs, outputs, clobbers }`
design. Hand-written assembly leaves the language, so there is no inline
assembly path and no assembly dialect for input. Instructions that have a
generic operation use it. An instruction with no generic equivalent is a target
overload, and it declares its machine effects so the backend stays correct.

The former `[build] asm` key is removed. Its only role was the input dialect of
inline assembly, which no longer exists. The `--emit asm` listing keeps its own
output dialect.
