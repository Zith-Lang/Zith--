# Zith

This glossary records terminology for the full Zith language design. Zith and Zith-- are sibling languages with separate contracts; these terms do not define Zith--.

## Error handling

**Fallible**:
A capability trait for a type with valid and invalid states.
_Avoid_: Failable

**Error**:
A marker capability that classifies an invalid value as an error; `Nil` is invalid but is not an error.

**catch**:
A lexical observer for operation failures whose invalid values implement `Error`; it does not
handle `Nil`.
_Avoid_: fail (for this handler)

## Low-level operations

**Register binding**:
A binding introduced with the `$` sigil (`let $r`, `var $r`) whose value the
backend materializes in a register it allocates. The sigil never pins a
physical register.
_Avoid_: physical register, pinned register

**Ghost argument**:
A parameter that participates in analysis only and never appears in the ABI;
globals are exposed to analysis this way.
_Avoid_: hidden parameter, implicit parameter

**Generic operation**:
A built-in low-level operation (for example `mov`, `add`, `cmp`) whose
semantics the compiler knows and the backend lowers, rather than a target
instruction spelled directly.
_Avoid_: instruction, opcode

**Target overload**:
A target-specific declaration that supplies the effect, clobber, and emulation
contract for a generic operation on one target; a build for a target with no
matching overload errors unless the operation is emulable.
_Avoid_: platform variant (that is the import mechanism, not this)

**Operand effects**:
The effect axis of an operation on its operands: `pure`, `mutates`, or
`consumes`. This is where NRA reasoning applies.
_Avoid_: side effects (too broad)

**Machine effects**:
The effect axis of a call-like operation on machine state: its clobber set, its
memory effect (`reads_memory` / `writes_memory`), and `noreturn`.
_Avoid_: clobber effects (clobber is one field of this axis, not the axis)

**Clobber**:
The set of registers a call-like operation implicitly overwrites; a field of
machine effects.
