# Raw Macro Example Calls A Function

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Does the Zith-- contract example `raw macro dbg(x) { @println(x) }`
mark a valid use, or is `println` (a function) not callable through `@name(...)`?

**Evidence:** `docs/Zith--.md:1360-1361` marks the example `// Aceite`. `println`
is a function in `stdlib/std/io/console.zithm:343` and `:357`, and
`docs/Zith--.md:140-155` documents it as a function. A program that imports
`from std/io/console{println}` and calls `@dbg("hi")` still fails with
`E2011 in expansion of macro 'dbg': unknown macro 'println'` (probed with the
current `build/zithc --no-cache check`). Macro calls use `@name(...)`, and no
macro named `println` exists.

**Decision:** Decide the example's meaning. If the contract keeps it as an
accepted example, the compiler must resolve `@name(...)` to functions in
macro bodies, or the example is rewritten to call a macro. If it was meant
as a function call, the example is rewritten to `println(x)` and the `@` is
removed.

**Dossier:** none yet; the evidence above is the dossier.
