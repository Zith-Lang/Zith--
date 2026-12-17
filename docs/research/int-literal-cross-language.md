# Integer Literal Parsing Across Languages

Status: exploratory comparison, not a design decision.

This is a focused case study of one compiler helper, `zith::support::detail::digitValue`, expressed in Zith-- and compared with the larger parsing boundary in C++, Rust, and Zig. The prototype is `examples/int-literal-digit.zithm`. It does not replace the compiler helper or change accepted syntax. The broader, cross-subsystem survey is [compiler-cross-language-survey.md](compiler-cross-language-survey.md).

## Existing C++ behavior

`src/support/int-literal.hpp` has a constexpr helper that maps ASCII decimal and hexadecimal digits to values, then rejects values outside the requested base. `shapeOf` handles an optional sign, Zith's `0x`/`0c`/`0b` prefixes, integer suffixes, and invalid digits. `parseIntegerLiteralValue` accumulates into `uint64_t` with an explicit overflow check. The public parser then handles signed output.

The C++ implementation centralizes the rules and can be called from the frontend and semantic analysis. The main limitation is not the helper itself: integer suffixes include 128-bit spellings, but this value parser intentionally stores at most 64 magnitude bits. That separation needs to stay explicit when comparing a full frontend parser with a library integer parser.

## Zith-- prototype

The sample expresses the digit mapping using a mutable local, character comparisons, and an explicit fallback. It type-checks and runs with the repository's current compiler. No allocation or standard-library dependency is required.

The most visible friction is ergonomics around small pure helpers. C++ can mark this function `constexpr` and `noexcept`, while the prototype has no corresponding compile-time contract. The first compile exposed two concrete translation differences: Zith-- uses `and` rather than `&&`, and character arithmetic needs explicit `as i32` conversions. Its conditional chain uses `else (condition)`, not the deprecated `else if (condition)` form. These were corrected in the sample. The direct translation also does not yet cover prefix recognition, suffix stripping, accumulation, or overflow. Those are deliberately out of scope for this first seam, not claims that Zith-- cannot express them.

## Comparison

| Concern | Current C++ | Zith-- prototype | Rust | Zig |
|---|---|---|---|---|
| Digit mapping | Small constexpr helper | Directly expressible | `char::to_digit(radix)` is built in | Standard-library formatting helpers are the likely route, exact API not verified |
| Overflow policy | Explicit status, no truncation | Not in this helper | `checked_mul` / `checked_add` or `from_str_radix` | Checked arithmetic can use overflow builtins or checked operations |
| Full source grammar | Explicitly owned by compiler helper | Not prototyped yet | Must still implement Zith's suffixes and `0c` prefix | Must still implement Zith's suffixes and `0c` prefix |
| Compile-time evaluation | `constexpr` | Not demonstrated | `const fn` when its operations are const-compatible | `comptime` evaluation |
| Standard library dependency | None in this helper | None | Standard library offers parsing conveniences | Standard library API name/version is not verified here |

Rust's standard radix parser does not by itself establish Zith's lexer grammar, suffix policy, or two's-complement bit-pattern behavior. Zig's standard-library APIs are version-sensitive, and Zig is not installed in this environment, so the Zig row is a research lead rather than a locally verified compile result.

## Difficulties and limits found

- A one-function rewrite compares language expression, not the compiler subsystem. It does not demonstrate diagnostics, source spans, suffixes, signed-minimum handling, or overflow behavior.
- The compiler helper's contract is broader than a host language's integer parser because it must agree with the Zith-- lexer and semantic analysis.
- Rust is installed, but a separate Rust executable would compare implementations rather than prove semantic equivalence. No Rust implementation was added for that reason.
- Zig is unavailable in the current environment. Its current API and exact version were not verified.
- No bug was confirmed in the reviewed C++ helper, so this task does not alter its behavior. In particular, expanding the prototype into a second production parser would create drift risk without an approved implementation plan.

## Verification

The Zith-- sample was checked and run with the repository build. `main` returns zero for the `F` in base 16 case. The full C++ test suite was not run because no production code or tests changed.
