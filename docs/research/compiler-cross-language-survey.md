# Compiler Codebase Across C++, Zith--, Rust, and Zig

Status: exploratory codebase survey, not an implementation proposal.

This document compares the main compiler subsystems in the current C++ implementation with how the same responsibilities would likely be expressed in Zith--, Rust, and Zig. It is a map of representative seams, not a file-by-file translation or a claim that a replacement compiler was built. The goal is to record practical friction, invariants, and edge cases that matter before anyone proposes a port.

The focused integer-literal case study is in [int-literal-cross-language.md](int-literal-cross-language.md). Its Zith-- sample is an illustration of syntax only and does not replace compiler code.

## Current shape

The active compiler is C++23. `CompilationSession` orchestrates the documented stages:

```text
Source → Lex → Scan → Import → Resolve → Sema → Comptime/Solve → SRA → HIR → Codegen → Cache
```

Representative implementation anchors inspected for this survey:

- `src/frontend/ast-lowerer.cpp`, `frontend-expr-operator.cpp`, `frontend.hpp`: tokenization, spans/trivia, AST lowering, operator precedence, depth limits.
- `src/session/frontend-context.hpp`, `compilation-session.cpp`: immutable source records, module analysis, pipeline orchestration, reusable frontend context.
- `src/sema/sema-modern.cpp`, `sema-expr.cpp`, `sema-modern.hpp`: per-module type analysis, inference, diagnostics, facts consumed by later passes.
- `src/sema/hir-lower-modern.cpp`, `src/hir/hir-expr.hpp`, `hir-module.hpp`: typed source to HIR, arena storage, tagged expression variants and explicit blocks.
- `src/codegen/codegen-emit-expr.cpp`, `codegen.cpp`: HIR visitor to LLVM, error propagation, IR verification.
- `src/vm/hir-to-vm.cpp`, `vm-v2.cpp`, `src/interp/hir-interpreter.cpp`: portable lowering and two independent execution paths over HIR/VM representations.
- `src/cache/`, `src/zirl/`, `src/session/persistent-cache.cpp`: durable artifact encoding, validation, ABI identity, cache hydration.
- `src/diagnostics/`, `src/memory/`, `src/types/`, `src/symbols/`: shared contracts beneath those passes.

The repository also contains formatter, IDE/LSP, C interop, C API, package manager, WASM playground, docs generation, and CLI code. They are included in the subsystem map below, but not all their internals received equal-depth inspection in this pass.

## Cross-language comparison

| Concern | Current C++ | Zith-- | Rust | Zig |
|---|---|---|---|---|
| Algebraic data | `std::variant` plus visitors for HIR; enums and structs for IDs and metadata | Tagged enums/structs are natural for AST/HIR, but ownership and collection APIs need more compiler-scale proof | Enums with payloads and exhaustive `match` fit AST/HIR well | Tagged unions and `switch` fit AST/HIR well |
| Failure flow | Project `Result`, status enums, null pointers at some LLVM seams, diagnostics side channel | Explicit result/status values fit the language, but ergonomics and scale need a real subsystem prototype | `Result<T, E>` and `?` make recoverable failures explicit; diagnostics still need spans/context | Error unions and `try` are direct; allocator and error-set choices become visible in signatures |
| Memory/lifetimes | Arena-backed AST/HIR, project containers, selected owning STL structures | Can use arena/allocator patterns, but the standard/compiler infrastructure needed to host a large compiler is not demonstrated by this sample | Borrowing is strong for immutable snapshots, but mutable recursive passes and self-referential arenas need careful IDs/arenas rather than references | Explicit allocators and arena allocators are straightforward, but allocator threading is pervasive |
| Exhaustiveness | `std::visit` can check variant coverage; other enum switches may have fallback cases | Exhaustiveness depends on language match/switch support and compiler diagnostics | Exhaustive matches make new AST/HIR cases visible at compile time | Exhaustive `switch` on tagged unions makes additions visible |
| Target/backend ecosystem | Existing LLVM C++ APIs integrate directly; C interop uses Clang/libclang | LLVM/Clang bindings and the compiler toolchain would be substantial external integration work | LLVM bindings exist, but FFI and unsafe lifetime boundaries remain | LLVM/Clang integration and cross-target host tooling need a selected, versioned route |
| Metaprogramming | Templates, constexpr, macros from LLVM/C++ | Compile-time and language macros differ from C++ templates; porting rules is not mechanical | Traits/generics provide strong abstraction, but compile-time evaluation differs | `comptime` is powerful for type-level code; it is not a drop-in replacement for runtime generic instantiation |

The table describes likely expression, not measured code size, speed, or safety superiority. No equivalent subsystem was implemented in Rust or Zig during this survey. Rust is installed locally; Zig is not.

## Subsystem notes

### 1. Frontend: source, tokens, syntax, AST

**Observed design.** The frontend retains source spans and trivia for lossless reconstruction and formatter/tooling use. Tokens refer to spans rather than owning each lexeme. AST lowering uses indexed tables and typed IDs. The parser has explicit depth protection and recovery paths. Operator precedence and context-sensitive cases such as generic angle brackets have dedicated helpers.

**How the same design would read elsewhere.** Rust would likely use `TokenKind` and AST enums, `Range<usize>` spans, and a borrowed source slice or `Arc<str>` owned by a snapshot. Parsing could return diagnostics alongside a partial tree, rather than treating every malformed token as an exception. Zig would likely use tagged unions for token/AST nodes, integer offsets, and allocator-backed `ArrayList`-style storage. Zith-- could express the syntax records and parser state, but the full source snapshot, dynamic tables, recovery machinery, and IDE contract need a larger test than the digit helper.

**Pain and edge cases.** The grammar is not just a collection of token patterns. `..`/`...`, `|`/`||`, generic `<...>` versus comparisons, nested delimiters, raw strings, comments, malformed UTF-8/bytes, EOF after an opener, and parser recovery all affect spans and subsequent parsing. A port that only accepts valid programs would miss formatter and IDE behavior. Recursion depth must fail with a diagnostic and leave the parser able to make progress, rather than overflow the host stack or spin on an unconsumed token.

### 2. Modules, source identity, and session pipeline

**Observed design.** `FrontendContext` registers source under canonical paths and content fingerprints, exposes immutable source records, analyses import closures, and supports bounded frontend worker counts. `CompilationSession` sequences the passes and carries project configuration and diagnostic state. Tests assert deterministic output across serial and parallel frontend analysis.

**Likely language expression.** Rust can model source records as `Arc<SourceRecord>` and share immutable snapshots across worker threads, while `Send`/`Sync` constraints identify unsafe shared state. Zig can make the worker pool and allocator ownership explicit, but each queue, cancellation and cache policy becomes manual. Zith-- would need mature filesystem, threading, synchronization and hashing APIs before this part could be self-hosted practically.

**Pain and edge cases.** Canonical path aliases, the same file under different roots, changing source contents during a session, import cycles, target-specific variants, cancellation, worker-count determinism, and cache invalidation are observable behavior. Replacing IDs with raw pointers or references can make snapshot lifetime and parallel work harder to prove. The current C++ code already uses immutable records and explicit IDs to keep these boundaries stable.

### 3. Semantic analysis, type system, comptime, and ownership facts

**Observed design.** Sema resolves names, infers types, checks constraints and records typed maps and plans consumed by HIR lowering. It is stateful and spans multiple modules. Generic instantiation and compile-time solving are separate pipeline stages. SRA facts and call plans prevent later stages from independently re-deriving some semantic decisions.

**Likely language expression.** Rust enums and `Result`/diagnostic accumulators can make type cases and failures explicit, while the borrow checker may resist a design that mutates a type interner while borrowing definitions from the same store. Stable IDs and arenas are likely still useful. Zig's tagged unions and explicit error sets map cleanly to type cases, but dynamic maps, allocators and recursive visitors remain explicit. Zith-- has language-level types, traits, generics and ownership, yet using those same facilities to bootstrap semantic analysis is a circularity and compiler-completeness question, not a syntax question.

**Pain and edge cases.** Generic substitution, recursive return inference, overload selection, trait/interface constraints, ownership coercion, move/use-after-move analysis, optional narrowing, integer range bounds, and diagnostic spans can interact. The hard contract is that sema records decisions once and lowering consumes them. A translation that recomputes those decisions in codegen or VM would create backend drift. Tests must include both a valid program and precise rejected-program diagnostics, not just successful type inference.

### 4. HIR lowering and IR invariants

**Observed design.** HIR is an explicitly typed representation built in arenas, with expression nodes represented as a variant and control flow represented as blocks and terminators. The HIR verifier checks invariants before downstream consumers. Lowering carries canonical type information, ownership facts, call plans, and spans.

**Likely language expression.** Rust would benefit from exhaustive `match` over HIR variants and ownership of a module arena; mutable recursive construction might use IDs to avoid aliasing mutable references. Zig can use a tagged union and exhaustive `switch`, with arena allocation passed into constructors. Zith-- could encode IDs and records; the open question is how ergonomic and performant a very large number of heterogeneous nodes and passes remain.

**Pain and edge cases.** IDs must remain valid across arena lifetime, variant additions must reach all visitors, terminators must match control-flow edges, and source-level semantics must survive lowering (cleanup/defer, labelled exits, state tail calls, variadic slice decisions, safety checks). Errors must stop emission without leaving a half-valid HIR module that a backend later assumes is complete.

### 5. Native code generation and FFI

**Observed design.** Codegen maps HIR into LLVM IR, checks failures, and verifies functions/modules before handing them to optimization or target emission. It has explicit handling for target triples, calling conventions, ABI bridges, and state transitions. LLVM is a major direct dependency.

**Likely language expression.** C++ has the most direct fit because LLVM's primary APIs are C++ and this code already uses them. Rust can wrap LLVM through bindings or FFI, but lifetime, ownership, and LLVM version compatibility become an integration boundary. Zig can call C APIs well, but LLVM's principal API is C++; a C API or wrapper would need selection and maintenance. Zith-- would first need a dependable native FFI story and LLVM bindings before a full codegen port.

**Pain and edge cases.** LLVM values are tied to contexts/modules/builders; function signatures and calling conventions must agree exactly; invalid IR can crash later tools; pointer/address spaces vary by target; `musttail` has strict signature and placement requirements. These are not erased by a safer host language. A Rust or Zig port would improve some local invariants but still needs careful backend contracts and verifier tests.

### 6. Interpreter and portable VM

**Observed design.** There are multiple execution forms: a HIR interpreter and a bytecode-like portable VM. HIR lowers to VM instructions, runtime values track aggregates, pointers and object storage, and parity tests compare observable output and exit status between native and VM paths. Some VM gaps are explicitly classified rather than silently accepted.

**Likely language expression.** Rust's enums can make runtime values and opcodes exhaustive; mutable memory simulation would likely use indices/handles rather than references to avoid borrow conflicts. Zig's tagged unions and explicit allocators fit interpreters, with explicit trap/error outcomes. Zith-- can express state machines and typed values, but performance and memory-safety validation of a self-hosted VM need measurements and dedicated tests.

**Pain and edge cases.** Integer overflow semantics, signed shifts, division by zero, invalid registers, out-of-bounds memory, aggregate aliasing, call frames, cleanup, cancellation and output limits must agree across backends. Differential tests need observable behavior plus trap/error status. Running only a happy-path arithmetic example does not test memory or ABI boundaries.

### 7. Cache, ZIRL, packages, CLI, IDE, and diagnostics

**Observed design.** Cache and ZIRL code serialize compact records and validate lengths, versions, IDs, and fingerprints. The IDE converts byte spans into LSP positions. The CLI and package code handle filesystem paths, process execution, configuration and external tools. Diagnostics retain codes, source ranges and suggestions.

**Likely language expression.** Rust's ownership and `Result` fit parsing untrusted binary input, but byte offsets versus Unicode/LSP positions still require explicit conversion. Zig's explicit integer widths and allocator parameters suit binary formats, while every allocation/error path must be handled. Zith--'s language syntax can describe these algorithms, but host OS APIs, process management, concurrency, JSON/LSP, and library ecosystem are the main feasibility blockers for a complete compiler/tooling port.

**Pain and edge cases.** Truncated or oversized artifacts, arithmetic overflow in length calculations, stale ABI revisions, path traversal, symlinks, Unicode columns, cancellation, process exit statuses, and partial file writes are important boundaries. Cache bugs can turn otherwise correct compiler logic into wrong results, so serialization and identity deserve the same cross-language scrutiny as parsing.

## Edge-case checklist for future comparisons

A useful translation exercise should preserve at least these cross-cutting cases:

1. Invalid input produces a stable diagnostic with the correct file and span, then parsing continues safely.
2. Deep nesting reaches a controlled depth diagnostic rather than stack exhaustion.
3. Compilation output and diagnostics are deterministic across worker counts.
4. Every HIR/bytecode variant is handled or rejected explicitly when a new variant is added.
5. Integer and layout arithmetic rejects overflow before allocation, indexing or serialization.
6. A failed pass never leaves an artifact that downstream stages consume as valid.
7. Native and portable execution agree on output, exit status, traps, and externally visible side effects for supported cases.
8. Source snapshots, arenas, interned strings, and cache records outlive every ID/reference that points into them.
9. ABI details remain explicit: target, alignment, ownership, calling convention, variadic arguments, and opaque identity.
10. Tooling preserves source fidelity, trivia, Unicode position mapping, and diagnostics as well as compilation success.

## Findings and limits

- This survey confirms that the translation problem is mainly about preserving subsystem contracts, not converting syntax line by line.
- C++ currently has a practical advantage at the LLVM/Clang boundary and the existing dependency ecosystem. That is an ecosystem observation, not a claim that C++ is safer or intrinsically simpler.
- Rust appears strongest for making data variants and recoverable failures explicit, with borrow-checker pressure around mutable compiler passes and arena-backed graphs as a known design cost.
- Zig appears strong for explicit low-level representation and allocator control, with manual allocator plumbing and version-sensitive standard-library APIs as costs.
- Zith-- has compiler-relevant language features, but this pass does not establish that its host libraries, tooling, concurrency, filesystem and native backend integration are sufficient for self-hosting the current codebase.
- No production code was changed and no defect was confirmed in the inspected excerpts. Any future defect report should name a reproducer and test before proposing a fix.
- Rust compiler/API details were compared against the installed toolchain and official Rust documentation search. Zig is not installed, so Zig descriptions remain conceptual and version-sensitive. No benchmark or full alternate-language implementation was run.

## Next useful investigation slices

To turn this survey into stronger evidence, take one vertical slice at a time: (1) lexing plus malformed-input diagnostics, (2) a small typed HIR pass plus verifier, (3) a VM opcode and trap behavior, and (4) binary artifact decode with corruption cases. For each, write equivalent minimal code in the candidate host language, run the same input corpus, compare outputs and diagnostics, and record compile-time, allocations, and code size. Do not infer whole-compiler performance from a single helper.
