# Standard Library I/O and Format Contract

The first user-facing stdlib I/O surface is `print`/`println`/`input` backed by the `Formatable` and `ParseInput` traits. `print` and `println` take a `[]char` format message plus a homogeneous variadic tail of `dyn Formatable` values; `#` in the message marks one positional value and `\#` is the literal escape. `input()` returns an owning `InputLine` wrapper with `text`, `ok`, `parse<T>`, and `destroy`. The prompt overload `input(allocator, msg, values)` formats a message through the same contract and returns an `InputResult` that carries the line plus the prompt's `IoError`. Resource errors are carried by a plain `IoError` enum instead of a failable result because Zith-- avoids `T!` in this stdlib contract.

Status: accepted (print/println/input and Formatable)

Considered Options:

- Using `string` or `*char` as the message type. The current compiler models string literals as `*char` with an implicit `[]char` adapter; `[]char` keeps a length and avoids mixing raw pointers with format parsing.
- Using `T!`/`void!` for output failures. Zith-- intentionally keeps the stdlib surface simple and the user explicitly rejected failable error unions here; a named `IoError` result is idiomatic and stable.
- Treating placeholders as compile-time syntax. The lexer already decodes `\#` into a literal `#`, so a runtime parser alone cannot know which `#` was escaped; the contract therefore introduces an internal sentinel for `\#` so the runtime scanner can distinguish a literal mark from a placeholder.
- Restricting `Formatable` to aggregates. `dyn` erasure already exists for
  structs/enums/unions, but supporting built-in values requires extending
  erasure to `[]char`, `*char`, `bool`, `i32`, `u32`, `i64`, `u64`, `f32`, and
  `f64`; this ADR explicitly includes that compiler change.

Consequences:

- `Formatable`, `FormatBuffer`, `ParseInput`, `IoError`, `InputLine`, and `InputResult` become public stdlib contracts documented in `CONTEXT.md` and `docs/20-standard-library.md`.
- `print`/`println` own a reusable `FormatBuffer` per call, append chunks, then write once (with `\n` added by `println`).
- `InputLine` owns its allocated buffer and requires `destroy(var self)`; parsing is delegated to primitive `ParseInput` implementations.
- `InputLine.parse<T>` names the parse method; the `ParseInput` trait owns `fn parse(self: view InputLine): ?Self`, so the method and the trait use the same verb.
- The prompt overload `input(allocator, msg, values): InputResult` renders `msg` and `values` through the format contract before touching stdin. When the prompt write fails, `input` returns the failing `IoError` in `InputResult.status` and does not read stdin. `InputResult` mirrors `FormatResult`: `pub struct InputResult { line: InputLine, status: IoError }`.
- `ParseInput`, `InputLine.parse<T>`, and the primitive implementations for
  `i32`, `bool`, `f32`, `f64`, and `u32` are shipped in `std/io/console`;
  `*char` parsing remains out of scope.
- A compiler change is required so primitives can be erased to `dyn Formatable`; without it the variadic signature cannot accept primitive values.
- Missing placeholder arguments are not fatal: a placeholder with no value renders `{absent}` and the call returns `IoError.Ok`.
- Error variants use the `f` prefix convention (`fAllocation`, `fWrite`) for the standard library.
- Normal string and char literals still decode `\#` to `#`; `decodeEscapes` exposes `keep_marker` so a format-message lowering path can preserve the sentinel instead.
