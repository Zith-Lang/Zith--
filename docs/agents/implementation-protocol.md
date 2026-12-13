# Implementation Protocol

Use this protocol for bounded implementation work with ordered, dependent
steps. It keeps exploration, tests, implementation, and verification on one
repeatable path. Skip Sequenta for a single atomic edit or a request that does
not ask for implementation.

## 1. Establish the Boundary

1. Read the repository instructions and identify the canonical specification,
   relevant context glossary, ADRs, implementation status, and area memory.
2. Inspect `git status --short`. Preserve every pre-existing user change.
3. Search the repository's semantic index before source inspection. If the
   configured semantic service is unavailable, use the documented local RAG
   fallback. Inspect file structure before reading focused source ranges, and
   inspect usages before editing existing symbols.
4. Separate accepted behavior from deferred work. Record any unresolved
   contract decision and ask the user before making a choice that changes
   observable behavior.
5. Name the public test seam and its limits. Get user confirmation before
   writing tests when the seam has not already been agreed.

Completion criterion: the implementation boundary, excluded work, and
confirmed test seam are explicit.

## 2. Record the Sequence

1. Read the Sequenta skill at
   `/home/diogo/.byteask/skills/sequentia/SKILL.md`.
2. Add `module.sequenta` and `context.sequenta` beside the relevant plan.
   Give each task a stable symbol, declared dependencies, a concrete
   implementation boundary, and observable test cases.
3. Run `agent-run -t 30 -c 50 -- python3 /home/diogo/.byteask/skills/sequentia/scripts/sequenta compile <directory-containing-module-folders>`.
   Resolve malformed declarations or references before implementation.
4. Run `agent-run -t 30 -c 50 -- python3 /home/diogo/.byteask/skills/sequentia/scripts/sequenta orient <directory-containing-module-folders> --module <Module::Symbol>` and
   `agent-run -t 30 -c 50 -- python3 /home/diogo/.byteask/skills/sequentia/scripts/sequenta next <directory-containing-module-folders> --module <module>`.
   `orient` requires a task symbol. Work only on the task reported ready by `next`.
5. Record state only through `checkpoint` and `verify`. Never hand-edit
   `.sequenta/state.json` or `.sequenta/trace.log`.

Completion criterion: Sequenta compiles, the first task is ready, and its
contract and dependencies are visible in the orientation output.

## 3. Implement Vertical TDD Slices

For each ready task:

1. Checkpoint the task as `work`.
2. Add one test at the confirmed public seam for the next behavior.
3. Run only that test and confirm it fails for the intended missing behavior.
   If it fails to compile or fails for an unrelated reason, diagnose that
   first; do not count the run as a red test.
4. Implement the smallest change that makes that test pass.
5. Re-run the focused test and relevant type-check/build target. Keep the test
   and implementation together as one vertical slice.
6. Repeat steps 2-5 for the next behavior in that task. Do not write the full
   test suite ahead of its implementations.
7. Run formatting and static checks for changed C++ where applicable.
8. Checkpoint the task as `test` only after its focused verification passes.
   Run `verify` with that verification command and require a successful result
   before treating the task as `done`.

Completion criterion: every promised behavior has a passing seam test, and
the task's Sequenta status is `done`.

## 4. Integrate and Review

1. Build affected targets incrementally in the existing build tree, using the
   repository's required `agent-run` wrapper and job limit.
2. Run the tests that cover the change, then the full suite once at the end.
   Do not reconfigure, delete, or replace a build tree that already exists.
3. Update the canonical spec, implementation status, and user documentation
   only where the delivered behavior changes their claims.
4. Review the complete diff for scope, regressions, formatting, and accidental
   inclusion of pre-existing changes. Run `git diff --check`.
5. Use the repository review process when available. Report any check that
   could not run and the remaining uncertainty.
6. Commit only the task's own, reviewed changes. Keep unrelated worktree
   changes unstaged and uncommitted.
7. Finish with Sequenta verification for the final acceptance command and a
   concise outcome stating changes, checks, and unverified items.

Completion criterion: the reviewed diff contains only intended task changes,
required verification is recorded, and the final report distinguishes tested
behavior from anything still unverified.
