# Unknown `@` Call Is Accepted And Runs With Exit Code 44

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** `Zith--` documents `@`-prefixed names as compiler built-ins (`@assert`, `@check`, `@log`, `#[test]`) in `docs/impl-status.md`. An unknown `@` call is accepted by `check` and runs to a fixed exit code.

**Evidence (probes in `/tmp/zprobe/adr2/`, not kept):**

- `return @zzz_nao_existe(1);` passes `build/zithc --no-cache check` (`[ok] check passed`).
- The same program with `run` exits with code 44, independent of the argument.
- `return @mov(7);` also passes `check` and exits with code 44.
- `return @assert(1 == 2);` fails `check` (exit 1), so `@assert` is handled and `@`-calls are not all rejected.
- `@add`, `@mov` and the other generic operations are described as the Zith language surface in `docs/specs/generic-operations.md` (status `draft`) and `docs/adr/0072-generic-operations-and-register-sigil.md` (status `accepted`, Zith full, not Zith--). No `impl-status.md` row covers them.
- No diagnostic for an unknown `@` name was found by searching `src/` for "unknown" with `@`. The cause of exit 44 was not traced.

**Why it matters:** an unknown built-in should be a diagnostic. An unnamed status (exit 44 with a valid program) hides typos and makes the built-in list unverifiable.

**Decision:** Owner must choose. Either reject unknown `@` names with a diagnostic and add a `impl-status.md` row for the built-in set, or document `@`-names that are accepted as Zith full surface and not yet in Zith--. This dossier does not choose.

**Reproduction:**

```
fn main(): i32 {
    return @zzz_nao_existe(1);
}
```

Run `build/zithc --no-cache check` (passes), then `build/zithc --no-cache run` (exit 44).
