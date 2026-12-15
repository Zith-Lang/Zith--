# VM sandbox contract

Status: accepted.

Accepted by the owner on 2026-12-15.

## Context

The runtime has two separate VM designs. The VM Sandbox refines the current
VM v2 for restricted execution, including the browser playground. A separate
native VM will replace the normal native dispatch with Zith `state`s compiled
through LLVM. The native VM is unrestricted by this sandbox contract.

The VM Sandbox is not process isolation. It does not use seccomp, OS resource
limits, or a separate process. It bounds guest execution and output, and it
exposes host capabilities only through adapters supplied by the runner.

## Decision

- `zithc run --sandbox` selects the VM Sandbox explicitly, even when native
  execution is available. It must not silently fall back to native execution.
  A build without the VM Sandbox reports that the requested mode is unavailable.
- The browser playground uses the VM Sandbox by default. The ordinary native
  run path uses the separate native VM and does not inherit sandbox limits.
- Each VM Sandbox run receives a `SandboxOptions` value with configurable
  `maxInstructions`, `maxOutputBytes`, and `timeout`. Proposed initial defaults
  are 1,000,000 executed VM instructions, 64 KiB of captured output, and a
  two-second wall-clock timeout. The runner can set each limit independently.
  A non-positive limit is invalid rather than an implicit request for no limit.
- The instruction budget is shared across all guest function calls. The VM
  checks the wall-clock deadline during dispatch and stops before executing the
  next instruction after expiry. Output is checked before it is appended or
  passed to the runner. The existing guest linear-memory capacity remains a VM
  memory bound and is not changed by this policy.
- The sandbox never resolves a guest extern by looking up or calling a native
  symbol. The runner supplies an explicit adapter set keyed by extern name.
  Each adapter receives VM-controlled context and guest values, and can use the
  sandbox's bounded input/output and guest-memory interfaces. It does not
  receive unchecked host pointers into guest memory.
- An extern is available only when the runner has supplied its adapter. The
  native CLI supplies adapters for its selected host input/output behavior and
  VM-local C-library helpers. The browser playground supplies browser-backed
  input/output adapters and VM-local C-library helpers. A missing adapter is
  denied. This keeps the exposed capability list configurable per runner,
  rather than hard-coding a blanket denial of `getchar` or another symbol.
- The initial adapter set may cover the existing VM v2 extern surface, including
  `puts`, `putchar`, `write_stdout`, `getchar`, allocation helpers, and
  string/memory helpers. Each exposed name must map to an implementation
  supplied by the runner. No extern is implicitly available by its spelling.
- A missing adapter or exhausted instruction, output, or time budget returns a
  distinct `RunStatus::SandboxViolation`, not `RunStatus::Trap`. The result
  carries stable runtime code `R10005` and a specific message, such as
  `R10005: no sandbox adapter for extern 'getchar'` or
  `R10005: sandbox wall-clock timeout exceeded`. The CLI reports the code and
  message as a normal execution error. The playground reports the same code
  and message through structured diagnostics and a distinct additive sandbox
  status. Existing status values remain unchanged. User cancellation keeps its
  existing separate status.
- The sandbox emits no trace or policy log by default. The VM API leaves room
  for a later opt-in structured event sink for adapter calls and policy
  decisions. Trace events must not be mixed into program output.

## Relationship to the native VM

The native VM is a separate implementation that replaces the normal native
execution dispatch with Zith `state`s compiled through LLVM and linked through
FFI. It has no sandbox limits or sandbox adapter policy. The VM Sandbox remains
the restricted VM v2 path for the playground and explicit `--sandbox` runs.
Neither VM silently changes into the other at runtime.

## Considered options

- **Use fixed limits compiled into the VM.** Rejected. The runner needs to set
  instruction, output, and timeout budgets for its environment.
- **Resolve guest externs directly to same-named native symbols.** Rejected.
  Only an explicitly supplied adapter may provide an extern capability.
- **Deny every extern or always deny input.** Rejected. Runners differ in which
  capabilities they can safely provide. The adapter set is the allowlist.
- **Treat policy violations as traps.** Rejected. A sandbox denial is an
  expected policy result and needs a separate status and stable diagnostic.
- **Apply sandbox limits to the native VM.** Rejected. The native VM is a
  separate, unrestricted execution path.
- **Use process controls such as seccomp or OS resource limits.** Rejected.
  The contract is enforced inside the VM and must also work in WebAssembly.

## Consequences

- VM Sandbox needs per-run options, a shared instruction counter, an output
  budget, a deadline check, and a distinct result status.
- The extern dispatch path needs an explicit adapter registry. All call forms,
  including scalar, range, and reference calls, use the same registry.
- The runtime error-code table reserves `R10005` for sandbox violations.
- The CLI and playground preserve the diagnostic code and message. The
  playground's existing status values remain stable, with a new status for
  sandbox violations.
- These limits reduce unbounded VM work, output, and host capability exposure.
  They do not isolate the compiler process or constrain code outside the VM.

## Approval needed

Please confirm or revise the adapter model and proposed defaults before
implementation: 1,000,000 VM instructions, 64 KiB captured output, a two-second
timeout, browser-provided adapters in the playground, runner-provided adapters
in the native CLI, and no restrictions on the separate native VM.
