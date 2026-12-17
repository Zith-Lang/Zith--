# Native VM state-dispatch

This plan records the native computed-dispatch build path and the current
incremental opcode coverage. The C++ VM remains the Sandbox implementation and
the no-LLVM/WASM configurations do not link the generated Zith state object.

## Build order

```text
zithcLib (C++ compiler/runtime, LLVM enabled)
  └─ zithc-bootstrap
       └─ compile native-vm-dispatch.zithm to an object
            ├─ rename the exported Zith trampoline symbol with objcopy
            ├─ link object + C++ trampoline into test-native-vm-dispatch
            └─ link object + C++ trampoline into zithc
```

`zithc-bootstrap` and final `zithc` link the same `zithcLib`. The bootstrap
compiler does not depend on the generated object, so the dependency graph is
acyclic. The custom command writes generated files beneath the CMake binary
directory.

## ABI and dispatch boundary

`native-vm-dispatch.zithm` exports an ordinary Zith trampoline that docks into
opcode states. Each state calls `zith_vm_execute_simple` through the stable C
ABI, then uses the returned next opcode to jump to its state. Branch states use
the selected target instruction's opcode; `Ret` returns the frame result to
`runFunction`. A contiguous run of supported instructions remains in the Zith
state chain rather than returning to the C++ opcode switch. Calls may nest
`runFunction` frames; state-to-state transitions themselves are tail jumps.

The C++ callback still performs instruction semantics. This is dispatch
integration, not a claim that the opcode operations themselves have been
reimplemented in Zith. Opcodes not admitted by `isNativeSimpleOpcode` continue
through the existing C++ switch. Sandbox execution bypasses the state runner.

## Current opcode audit

Source of truth: `src/vm/typed-ir.hpp`, `src/vm/native-vm-dispatch.zithm`, and
`isNativeSimpleOpcode` in `src/vm/vm-v2.cpp`.

| Op | Current path |
|---|---|
| `LoadConstI32` | Zith state → C++ semantics; Zith selects next state |
| `LoadConstI64` | Zith state → C++ semantics; Zith selects next state |
| `LoadConstI64FromPool` | Zith state → C++ semantics; Zith selects next state |
| `LoadConstF32` | Zith state → C++ semantics; Zith selects next state |
| `LoadConstF64` | Zith state → C++ semantics; Zith selects next state |
| `LoadString` | Pending; C++ switch fallback |
| `LoadFnRef` | Pending; C++ switch fallback |
| `LoadExternRef` | Pending; C++ switch fallback |
| `Move` | Zith state → C++ semantics; Zith selects next state |
| `AllocBytes` | Zith state → C++ semantics; Zith selects next state |
| `MallocBytes` | Zith state → C++ semantics; Zith selects next state |
| `StoreBytes` | Zith state → C++ semantics; Zith selects next state |
| `StoreI8` | Zith state → C++ semantics; Zith selects next state |
| `StoreI64` | Zith state → C++ semantics; Zith selects next state |
| `LoadBytes` | Zith state → C++ semantics; Zith selects next state |
| `LoadI8` | Zith state → C++ semantics; Zith selects next state |
| `LoadI64` | Zith state → C++ semantics; Zith selects next state |
| `IndexLoad` | Zith state → C++ semantics; Zith selects next state |
| `FieldPtr` | Zith state → C++ semantics; Zith selects next state |
| `MakeSlice` | Zith state → C++ semantics; Zith selects next state |
| `SlicePtr` | Zith state → C++ semantics; Zith selects next state |
| `SliceLen` | Zith state → C++ semantics; Zith selects next state |
| `MemCopy` | Zith state → C++ semantics; Zith selects next state |
| `Add` | Zith state → C++ semantics; Zith selects next state |
| `Sub` | Zith state → C++ semantics; Zith selects next state |
| `Mul` | Zith state → C++ semantics; Zith selects next state |
| `Div` | Zith state → C++ semantics; Zith selects next state |
| `Rem` | Zith state → C++ semantics; Zith selects next state |
| `BitAnd` | Zith state → C++ semantics; Zith selects next state |
| `BitOr` | Zith state → C++ semantics; Zith selects next state |
| `BitXor` | Zith state → C++ semantics; Zith selects next state |
| `Shl` | Zith state → C++ semantics; Zith selects next state |
| `Shr` | Zith state → C++ semantics; Zith selects next state |
| `Neg` | Zith state → C++ semantics; Zith selects next state |
| `Not` | Zith state → C++ semantics; Zith selects next state |
| `BitNot` | Zith state → C++ semantics; Zith selects next state |
| `Eq` | Zith state → C++ semantics; Zith selects next state |
| `Ne` | Zith state → C++ semantics; Zith selects next state |
| `Lt` | Zith state → C++ semantics; Zith selects next state |
| `Le` | Zith state → C++ semantics; Zith selects next state |
| `Gt` | Zith state → C++ semantics; Zith selects next state |
| `Ge` | Zith state → C++ semantics; Zith selects next state |
| `CallFn` | Zith state → C++ call handler; Zith resumes at next state |
| `CallRange` | Pending; C++ switch fallback |
| `TailCallRange` | Pending; C++ switch fallback |
| `CallFnRef` | Pending; C++ switch fallback |
| `CallRangeFnRef` | Pending; C++ switch fallback |
| `CallExtern` | Zith state → C++ extern handler; Zith selects next state |
| `CallExternRange` | Zith state → C++ extern/I/O handler; Zith selects next state |
| `CallExternRef` | Zith state → C++ extern handler; Zith selects next state |
| `Ret` | Zith state → C++ frame-return handler |
| `Branch` | Zith state → C++ target calculation; Zith selects target state |
| `Branch2` | Zith state → C++ target calculation; Zith selects target state |
| `Jump` | Zith state → C++ target calculation; Zith selects target state |
| `NullDeref` | Pending; C++ switch fallback |
| `Trap` | Pending; C++ switch fallback |
| `Panic` | Pending; C++ switch fallback |

No opcode is represented by a pure-Zith implementation yet: supported states
all delegate instruction semantics to C++. Ten opcodes remain on the C++
fallback path: `LoadString`, `LoadFnRef`, `LoadExternRef`, `CallRange`,
`TailCallRange`, `CallFnRef`, `CallRangeFnRef`, `NullDeref`, `Trap`, and
`Panic`. The native VM must not be called complete until those paths are
integrated or explicitly accepted as fallback.
