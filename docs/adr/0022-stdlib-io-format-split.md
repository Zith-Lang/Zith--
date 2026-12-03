# Stdlib I/O Format Split

## Status

Accepted as scoped implementation; module split deferred.

## Context

`std/io/console` currently mixes `input()`/`InputLine`/`ParseInput` with
`print`/`println`/formatting. The stdlib needs clearer seams: reading from a
console should not depend on the format contract, writing should make
formatting reusable by user types, and current examples/tests must not break.
At the time of this decision, variadic forwarding between stdlib functions
was rejected. The compiler now supports explicit slice forwarding with
`...values`. Qualified facade re-export still cannot preserve
`std.io.console.*`.

The existing `Formatable` trait and `#`-placeholder runtime format are the
stable parts of the current console path. `FormatBuffer` owns allocator-backed
storage and is reused by `print`/`println`. The proposed change adds a sink
abstraction so formatting can write into `FormatBuffer` or a caller-provided
fixed slice. The compiler now supports mutable `dyn`/`lend` receivers for the
intended `TextSink` abstraction, but the stdlib migration has not been done.

## Decision

Keep the split scoped and deferred to the compiler-facade debt. In this
iteration, `format.zithm` owns `Formatable`, `FormatBuffer`, `FormatResult`,
`IoError`, and the owned free `format`. `console.zithm` remains the real module
for `InputLine`, `ParseInput`, `input()`, and the existing `print`/`println`.
The future split into `consoleIn`/`consoleOut` plus a qualified facade is
recorded in `docs/implementation-debt.md` and `CONTEXT.md`.

The adopted owned result is the current `format` surface. Generic
`Ok`/`Err` helper inference now works, so retaining `FormatResult` is a stdlib
choice rather than a compiler requirement:

```zith
pub trait Formatable {
    fn format(self, dest: lend FormatBuffer): IoError;
}

// Intended for the later TextSink migration:
// pub trait TextSink {
//     fn append(self: lend dyn TextSink, chars: []char): IoError;
// }
// pub trait Formatable {
//     fn format(self, dest: lend dyn TextSink): IoError;
// }

pub struct FormatResult {
    buffer: FormatBuffer,
    status: IoError,
}

pub fn format(allocator: dyn Allocator, msg: []char,
              values: [...]dyn Formatable): FormatResult;
```

The owned `format` overload accepts an allocator explicitly, and `FormatBuffer`
retains it for growth and destruction. A convenience overload without an
allocator parameter was added later: `format(msg, values)` delegates to the
explicit form with `HeapAllocator {}`, and the returned `FormatResult` still
retains that allocator. See [ADR-0067](0067-default-allocator-for-io-convenience-facades.md).

`console.zithm` also carries two console-contract amendments that do not change
the module split. `InputLine.cast<T>` is renamed to `InputLine.parse<T>` so the
method matches the `ParseInput` trait it delegates to; the trait signature is
unchanged. A new `input` overload takes the allocator, a `[]char` message, and a
`[...]dyn Formatable` tail, renders the prompt through the format contract, and
returns `InputResult`:

```zith
pub struct InputResult {
    line: InputLine,
    status: IoError,
}

pub fn input(allocator: dyn Allocator, msg: []char,
             values: [...]dyn Formatable): InputResult;
```

`InputResult` mirrors `FormatResult`. When the prompt write fails, `input`
returns the failing `IoError` in `status` and does not read stdin. The bare
`input(allocator): InputLine` overload keeps its current behavior.

## Consequences

Current console examples and tests keep compiling with their old HIR names.
The `cast<T>` → `parse<T>` rename and the prompt `input` overload are recorded
here; the module split itself stays deferred. `format` is available through `from std/io/format`; qualified facade access via
`std.io.console.*` remains a documented compiler debt. Generic `Ok`/`Err`
helpers, mutable `dyn`/`lend` receivers, and variadic tail forwarding with an
explicit `...slice` marker are now available. Migrating `Formatable` to
`TextSink` remains stdlib work, not a compiler blocker. `print`/`println`
still use their own formatting loop even though variadic forwarding is
available.
