# Register-Interpreter Comparison

Two interpreters for the same tiny register machine, written once in C++ and
once in Zith--, plus a driver that builds, validates, and times both. The point
is to compare dispatch styles on identical work:

- `cpp/interp.cpp` dispatches with a single `switch` over the opcode.
- `zith/interp.zithm` dispatches with `state` handlers: each opcode is a `state`
  and the machine `jump`s (a `musttail` tail call) to the next handler through a
  `state`-value table.

## The machine

Registers are `u64` (16 of them). The instruction set is a small arithmetic
core plus one `PRINT` instruction:

| Opcode | Name  | Effect                          |
|-------:|-------|---------------------------------|
| 0      | HALT  | return `r0`                     |
| 1      | LOADI | `rd = imm`                      |
| 2      | ADD   | `rd = ra + rb`                  |
| 3      | ADDI  | `rd = ra + imm`                 |
| 4      | SUB   | `rd = ra - rb`                  |
| 5      | MUL   | `rd = ra * rb`                  |
| 6      | PRINT | print `rd` as decimal           |
| 7      | JNZ   | if `rd != 0` jump to `imm`      |
| 8      | JMP   | jump to `imm`                   |

The shared program is `sum(i*i for i in 1..=N)`, printing the low 64 bits of the
sum. `N` is read from stdin as decimal, so the workload cannot be constant-folded
away; empty stdin falls back to the built-in default (`1000`). Both interpreters
compute the same checksum, which the driver verifies against an independently
computed reference before any timing.

## Running

Run a correctness smoke test from the repository root:

```sh
agent-run -t 300 -c 0 -- python3 benchmarks/interpreters/run.py \
    --iterations 1000 --warmups 0 --repeats 1
```

Run and save a local baseline:

```sh
agent-run -t 900 -c 0 -- python3 benchmarks/interpreters/run.py \
    --iterations 20000000 --warmups 2 --repeats 7 \
    --json-out benchmarks/interpreters/baseline.json
```

The C++ compiler defaults to `c++` (override with `--cxx` or `CXX`). The Zith--
compiler defaults to `./build/zithc` when present, otherwise `zithc` from
`PATH`; override it with `--zithc`.

## Notes on the numbers

Timings are wall-clock process launches, so they include each executable's
startup and scheduler noise, not just the interpreter loop. Compilation is
excluded from the measurement. The JSON file is a machine-specific snapshot, not
a portable performance promise. Re-run the same command after compiler changes
to build a comparable history on the same machine.

The C++ binary is also built as the CMake helper target `interp-cpp`; the
`test-interpreters` CTest case builds the Zith-- side through the real CLI and
checks that both agree with the reference checksum on several values of `N`.

## How the two behave

Both binaries are tiny (~21 KB) and compute the identical checksum. What differs
is the per-instruction dispatch cost, and it only shows once the loop dominates
the process launch. A sweep on one x86-64 host (min of 5 runs, GCC 14 / `zithc
--opt-level 3`) looks like this:

| N         | cpp min | zith min | zith/cpp |
|----------:|--------:|---------:|---------:|
| 1         | 0.85 ms | 0.38 ms  | 0.45     |
| 1 000     | 0.82 ms | 0.37 ms  | 0.45     |
| 1 000 000 | 6.85 ms | 5.93 ms  | 0.87     |
| 10 000 000| 61.6 ms | 55.8 ms  | 0.91     |
| 30 000 000| 183 ms  | 175 ms   | 0.95     |

Reading the table:

- Small `N` is dominated by process startup, not the interpreter. The Zith--
  binary links only `libc`, while the C++ binary also pulls in `libstdc++`,
  `libm`, and `libgcc_s`; on a cold-ish run that load cost makes Zith-- look
  faster below ~10k iterations. This is a launch artifact, not dispatch speed.
- Large `N` is dominated by the interpreter loop, and there the two are within
  noise of each other: Zith-- is at or slightly ahead (0.87x-0.95x of C++),
  i.e. the `state`/`jump` encoding matches or beats the single-frame `switch`.
  Normalizing by executed instructions (4 per iteration plus the prologue)
  gives ~1.7-1.9 ns/instruction for both.

Both dispatch through one module-level table. The C++ `run()` keeps one stack
frame and jumps inside it with a compiler-generated jump table
(`jmp *table[op]`). The Zith-- `state` machine is compiled to one function per
opcode; each handler ends in `musttail` (`jmp *table[op]` after restoring five
callee-saved registers) and indexes the shared `HANDLERS` constant directly
(`getelementptr @_zith_interp.HANDLERS, op`). The tail jump keeps the stack from
growing, and the table is a single global rather than rebuilt per handler, so
the per-instruction work is comparable.

This parity depends on the dispatch table staying a top-level `const`. Earlier
the codegen materialized a copy of the table on the stack in every handler
instead of addressing the global, which made the Zith-- side 1.6x-2.2x slower;
that was a codegen bug (indexing a `HirGlobalConstLoad` fell through to a
value spill), now fixed in `src/codegen/codegen-emit-agg.cpp`. Treat the
absolute milliseconds as host-specific; the ratio and the direction are the
durable result.

## Known edge case

`N = 0` does not terminate: the counter register starts at 0 and `SUB` wraps it
to `2**64-1`, so the loop runs ~1.8e19 times. This is the interpreter's own
semantics (u64 wraparound, matching C and Zith--), not a benchmark bug; the
driver's default and documented ranges stay above zero.
