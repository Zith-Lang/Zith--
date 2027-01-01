# Project Symbol Recommendations

Objective: make VS Code identifier completion recommend importable public symbols from project source roots and direct dependencies, while keeping suggestions valid as source overlays and project metadata change. Then close the verified command-feedback gaps in codegen and project creation.

Preconditions: work from `/home/diogo/Zith--` for this plan. The LSP checkout is `/home/diogo/zith-lsp`, its existing build tree is `/home/diogo/zith-lsp/build`, the extension checkout is `/home/diogo/zith-extension/vs-code`, and the current local LSP binary is `/home/diogo/zith-lsp/build/zith-lsp`. Run every build and test command through `agent-run`, with at most four build jobs. The LSP checkout has user changes in `src/features/completion.cpp`, `src/lsp/lsp-utils.cpp`, `src/lsp/lsp-utils.hpp`, and `tests/test_lsp.py`. Preserve those changes exactly while adding separate task hunks. The extension checkout is currently clean on `main`, five commits ahead of `origin/main`.

Files expected to change after explicit filesystem approval: `/home/diogo/zith-lsp/src/features/stdlib-symbol-index.hpp`, `/home/diogo/zith-lsp/src/features/stdlib-symbol-index.cpp`, `/home/diogo/zith-lsp/src/features/completion.hpp`, `/home/diogo/zith-lsp/src/features/completion.cpp`, `/home/diogo/zith-lsp/src/lsp/lsp-analysis-executor.hpp`, `/home/diogo/zith-lsp/src/lsp/lsp-analysis-executor.cpp`, `/home/diogo/zith-lsp/src/lsp/lsp-server.cpp`, `/home/diogo/zith-lsp/tests/test_lsp.py`, `/home/diogo/zith-extension/vs-code/extension.js`, and focused files under `/home/diogo/zith-extension/vs-code/test/harness/`.

Forbidden actions: do not reset, checkout, stash, or clean either sibling repository; do not replace or reconfigure an existing build tree; do not install or update the normal VS Code profile; do not publish or push a release; do not alter files outside this sequence without first recording why they are required.

## Steps

### 1. Establish the failing project-symbol contract

Goal: the JSON-RPC LSP harness proves that a public symbol under a configured project source root is missing from current identifier completion and records the exact expected completion item.

Sub-steps:
1. Re-run `agent-run -t 30 -c 50 -- git status --short --branch` in `/home/diogo/zith-lsp`.
2. Confirm the only pre-existing LSP changes remain in `src/features/completion.cpp`, `src/lsp/lsp-utils.cpp`, `src/lsp/lsp-utils.hpp`, and `tests/test_lsp.py`.
3. Add a test to `TestProjectAutoImportCompletion` in `/home/diogo/zith-lsp/tests/test_lsp.py`. Create a temporary project with `[paths].src_dir = ["src"]`, a public declaration in `src/lib/network.zithm`, and an open `src/main.zithm` containing a matching identifier prefix.
4. Assert that the completion result includes an item whose label matches the declaration and whose `additionalTextEdits` add exactly `from lib/network{ProjectOnlySymbol}` using the document newline convention.
5. Run `agent-run -t 300 -c 0 -- python3 -m unittest test_lsp.TestProjectAutoImportCompletion.test_public_symbol_from_nested_src_dir_is_suggested` from `/home/diogo/zith-lsp/tests`.

Expected output: before implementation, the single test fails because no matching completion item exists. The current direct probe returned `{"matchingLabels": [], "responseError": null}` against `/home/diogo/zith-lsp/build/zith-lsp`.

Failure checks:
- If the LSP process does not start or the request times out, the run is not a valid red test. Print the response and process stderr, then fix only the probe setup.
- If the red test returns a symbol without an additional import edit, tighten the assertion to the exact candidate contract before implementing.
- If the test passes against the existing binary, stop and report the binary hash and test output. Do not change the expected result to force a failure.

Success criteria: one deterministic failing regression identifies only the missing project auto-import behavior, with the exact intended import edit asserted.

### 2. Add project-root and dependency symbol recommendations

Goal: identifier completion recommends only public, importable project symbols from declared source roots and direct package dependencies.

Sub-steps:
1. Request filesystem approval before editing `/home/diogo/zith-lsp`. If approval is denied, keep the patch in `/tmp`, leave the sibling checkout unchanged, and report the patch path.
2. Extend the symbol-index abstraction in `/home/diogo/zith-lsp/src/features/stdlib-symbol-index.hpp` and `.cpp` so it can index multiple import roots while retaining the existing stdlib behavior.
3. Build project candidates from `projectImportCompletionRootsFor(projectRoot)`. Use all `projectModuleRootsFor(projectRoot)` only for semantic resolution of dependencies. Do not expose transitive-only packages as project import candidates.
4. Preserve the current manifest semantics: use every configured `src_dir`; use conventional `src/` only when the key is absent; do not fall back to `src/` when an explicit configured directory is missing.
5. Convert nested `.zithm` source paths to module paths using the compiler source extension helper. Treat `mod.zithm` as the module route for its containing directory.
6. Use the frontend's resolved bindings and `ModuleArtifact::publicSymbols` to reject private declarations, macros, unresolved imports, and declarations that cannot be selected by the emitted import syntax.
7. In `/home/diogo/zith-lsp/src/features/completion.cpp`, reuse the existing prefix, scope, and visible-symbol checks. Keep ordinary completion, import-path completion, and `workspace/symbol` as separate behaviors.
8. Preserve overloads and completion kinds. Emit an LSP `additionalTextEdits` entry containing a selective `from module{symbol}` import that does not overlap the primary completion range and uses the source newline convention.
9. Extend `TestProjectAutoImportCompletion` with public nested-source, private declaration, direct-versus-transitive dependency, two-root, duplicate-name, and function/type completion cases.
10. Build the existing LSP target with `agent-run -t 900 -c 0 -- cmake --build /home/diogo/zith-lsp/build -j4 --target zith-lsp`.
11. Run `agent-run -t 300 -c 0 -- python3 -m unittest test_lsp.TestProjectAutoImportCompletion test_lsp.TestProjectModuleRootCompletion test_lsp.TestStdlibAutoImportCompletion` from `/home/diogo/zith-lsp/tests`.

Expected output: the LSP target builds successfully and all focused import-path, stdlib auto-import, and project auto-import tests pass.

Failure checks:
- If a direct dependency's transitive import cannot be resolved while indexing, configure all semantic package roots but keep the candidate roots limited to direct dependencies.
- If duplicate declarations produce identical labels, preserve both only when the `detail` and import edit distinguish their modules. Otherwise deduplicate by symbol identity and import path.
- If private or transitive-only symbols are returned, fix root selection or resolved visibility filtering before proceeding.
- If existing tests that cover the dirty LSP hunks change behavior, stop and compare the complete worktree diff. Do not discard or rewrite the pre-existing hunks.

Success criteria: the new and existing focused LSP tests pass, and `git diff --check` reports no whitespace errors without changing the pre-existing LSP diff.

### 3. Keep project candidates coherent with overlays and filesystem changes

Goal: opening, editing, closing, or changing an indexed project file never leaves a stale auto-import candidate, without rebuilding the full project index synchronously on every keystroke.

Sub-steps:
1. Add public-seam regressions for `didOpen`, `didChange`, and `didClose` on an indexed module. Verify that an unsaved declaration replaces the disk declaration while open, and closing the document restores the disk declaration.
2. Add regressions for source-file creation/removal, `ZithProject.toml` `src_dir` changes, and `Zith.lock` direct-dependency changes.
3. Inspect `/home/diogo/zith-lsp/src/lsp/lsp-server.cpp` handlers `onDidOpen`, `onDidChange`, `onDidClose`, and `onDidChangeWatchedFiles`, plus `/home/diogo/zith-lsp/src/lsp/lsp-analysis-executor.cpp` cache ownership, before choosing invalidation points.
4. Reuse the shared `FrontendContext` overlay when resolving project symbols. Do not construct an unrelated context that reads stale on-disk text for an open file.
5. Add a project-index generation or per-source invalidation path. Ensure an index generation is published atomically and a request never observes a partially rebuilt candidate list.
6. Avoid synchronous whole-tree index rebuilds after each `didChange`. Coalesce rapid edits or update the affected module entry. Measure completion after warm-up on a deterministic project with at least 100 source files, recording cold-build and warm-completion timings.
7. Run the focused overlay and metadata tests, then rerun the LSP import and stdlib auto-import suites from Step 2.

Expected output: all overlay and filesystem invalidation regressions pass. The measured warm completion reuses the published index instead of scanning and parsing every project module again.

Failure checks:
- If `didOpen` or `didChange` leaves the disk declaration visible, verify that the current shared `FrontendContext` received `setOverlay` before index resolution.
- If `didClose` leaves the unsaved declaration visible, remove the overlay and invalidate only the affected cached module before rebuilding.
- If every edit causes a full index rebuild, do not accept the implementation. Add coalescing or per-module replacement and repeat the timing probe.
- If the behavior cannot be made coherent without a broad frontend architecture change, stop and report the minimal missing frontend API rather than weakening overlay assertions.

Success criteria: all three document lifecycle cases and disk/manifest/lockfile invalidation pass, with an index reuse path demonstrated by the warm-completion probe.

### 4. Verify the VS Code completion contract end to end

Goal: the actual extension completion provider applies the project symbol's selective import edit and does not suggest private or transitive-only declarations.

Sub-steps:
1. Request filesystem approval before editing `/home/diogo/zith-extension/vs-code`.
2. Add the project completion fixture to the existing completion harness in `/home/diogo/zith-extension/vs-code/test/harness/features-full.test.js`.
3. Configure the harness with `ZITH_TEST_SERVER_DIR` pointing to a directory containing the just-built `zith-lsp` and verify the selected binary path before running tests.
4. Assert the completion item label, `additionalTextEdits`, exact module path, and absence of private/transitive symbols through the registered VS Code provider.
5. Run `agent-run -t 900 -c 0 -- env ZITH_TEST_SERVER_DIR=/tmp/zith-current-lsp-server npm test` from `/home/diogo/zith-extension/vs-code`, replacing the directory only with the explicitly verified build directory.
6. Run `agent-run -t 30 -c 0 -- git diff --check` in `/home/diogo/zith-extension`.

Expected output: all downloader, helper, and harness tests pass, including the project completion assertions. No VS Code profile is changed.

Failure checks:
- If the harness starts the bundled server instead of the selected binary, stop and fix the environment override before interpreting the test.
- If an extension harness test writes to the extension checkout and the sandbox rejects it, request approval for that exact test command. Do not treat a sandbox-denied run as a code failure.
- If the provider returns the project item but VS Code refuses or overlaps the edits, correct the LSP edit range before proceeding.

Success criteria: the exact project completion edit passes through the real extension activation and provider harness, with the full extension suite green.

### 5. Correct remaining command feedback gaps

Goal: codegen-unavailable and project-creation failures produce one accurate, actionable VS Code message without contradictory success feedback.

Sub-steps:
1. Add a harness test that starts the actual extension, delivers `zith/codegenStatus`, and simulates `window/showMessage`. Assert that the custom status is logged to the Zith LSP output channel without displaying a second popup.
2. Change `/home/diogo/zith-extension/vs-code/extension.js` so `zith/codegenStatus` records status without opening another warning popup. Preserve the standard LSP `window/showMessage` for non-extension clients.
3. Add a `zith.build` harness case where `{success: true, codegenAvailable: false}` does not show “build succeeded” or imply an executable exists.
4. Add LSP regressions for `zith.new` when the destination already exists and when file creation fails. Require a stable `error` field in unsuccessful results.
5. Update the extension `zith.new` handler to display the server's `error` field and retain a generic fallback for older servers.
6. Build the existing LSP target, run the focused `TestCustomCommands` tests, run the focused extension harness tests, then run both complete suites once.

Expected output: one user-facing codegen warning per command flow, no success message that claims an executable exists, and specific project-creation failure text when the server provides a reason.

Failure checks:
- If `vscode-languageclient` still produces duplicate popups, inspect both notification paths and assert the combined flow, not isolated handlers.
- If a `zith.new` error path partially creates the project directory, make the operation transactional or remove only files created by that failed request before returning.
- If an older server omits `error`, retain the generic extension message and keep that fallback under test.

Success criteria: focused and full tests pass for codegen and `zith.new` outcomes, and the UI never reports a successful executable build when codegen is unavailable.

### Final acceptance

Run `agent-run -t 900 -c 0 -- cmake --build /home/diogo/zith-lsp/build -j4 --target zith-lsp`, then run the full LSP test suite with `agent-run -t 900 -c 0 -- python3 -m unittest discover -s tests -p 'test_lsp.py'` from `/home/diogo/zith-lsp`. Run `agent-run -t 900 -c 0 -- env ZITH_TEST_SERVER_DIR=<verified-server-dir> npm test` from `/home/diogo/zith-extension/vs-code`. Review both `git diff --check` outputs and the complete diffs against the initial statuses. Keep the goal active if any required regression, build, or full suite remains unverified. Do not install the extension in VS Code without explicit authorization.
