# LSP Completion and Extension Audit

This note records verified completion behavior, extension UX findings, and
test-environment constraints from the 2026-12-31 audit of the sibling LSP and
VS Code extension checkouts.

## Completion Boundaries

- Import-path completion in the current sibling checkout reads project
  `[paths].src_dir` and lockfile package module roots in
  `zith-lsp/src/lsp/lsp-utils.cpp`. These roots drive module-path suggestions.
- In the current sibling checkout, `StdlibSymbolIndex` is built only from the
  configured stdlib root. Ordinary completion has analyzed-file symbols,
  visible locals and parameters, and public members of resolved imports, but
  no unimported project-source or dependency auto-import candidates.
- The temporary candidate implementation adds project source roots and direct
  dependency roots to a project-aware importable-symbol index. It emits
  selective `from module{Symbol}` edits; this behavior is not yet in the
  current sibling checkout.
- The runtime probe with public `src/lib/secret.zithm` and
  `src_dir = ["src"]` returns no `secret` inline suggestion against the
  current sibling build. The temporary candidate passes the corresponding
  project auto-import regression tests.
- Do not conflate inline completion with `workspace/symbol`. A separate
  runtime probe returned the closed `src/lib/secret.zithm` declaration from
  `workspace/symbol`; workspace search is distinct from import completion.
- Workspace symbol indexing recursively scans each workspace root and accepts
  `.zithm` files; it does not use `[paths].src_dir` to limit candidates.
  Consequently, workspace symbol search can surface declarations under
  arbitrary workspace subdirectories that are not import roots. This is
  search/navigation, not a claim that those declarations are importable or
  should be offered as completion edits.
- `projectModuleRootsFor` keeps all lockfile packages available for semantic
  resolution. `projectImportCompletionRootsFor` limits suggested package
  imports to direct dependencies, and a regression rejects a symbol from the
  private transitive dependency of `logging`.
- The temporary `TestProjectAutoImportCompletion` suite covers public symbols
  in a nested custom `src_dir`, private-symbol suppression, source-file
  invalidation, manifest `src_dir` changes, lockfile changes, and
  direct-versus-transitive dependency recommendations.
- When `src_dir` is explicitly set to a missing directory, completion no
  longer falls back to an undeclared `src/` directory. The conventional `src/`
  fallback remains when no manifest `src_dir` is declared.

## Extension Messages

- `runWorkspaceCommand` now maps protocol command ids to readable labels.
  Request errors include the server reason and are also written to the Zith
  LSP output channel.
- Build/check failures direct users to compiler diagnostics in Problems, and
  offer an action to open that view. `zith.run` distinguishes unavailable LLVM
  codegen from compilation/launch failures and points to Problems or LSP
  output as appropriate.
- The current extension can receive `success: true` and
  `codegenAvailable: false` from `zith.build`. It currently shows both a
  no-executable warning and “Zith build succeeded.”, which implies an artifact
  that was not produced. A temporary candidate now reports that compilation
  checks passed but no executable is available, with a passing harness
  regression. This change is not yet ported to the sibling checkout.
- Build/run save all open documents first and stop if VS Code reports a save
  failure. Check/format continue to use the open-buffer overlay. Formatting
  reports when VS Code refuses the returned edits; an empty edit set remains
  a distinct informational case.
- The diagnostics harness verifies a misspelled local call publishes its
  structured “did you mean” suggestion and exposes the corresponding quick
  fix through `textDocument/codeAction`.
- Startup/setup errors are already surfaced: activation reports the thrown
  download/setup reason and suggests the retry command; explicit restart and
  update handlers also display caught error messages. The downloader writes
  its terminal error to stderr, which `runDownloadScript` includes in the
  surfaced error.
- Remaining `zith.new` message gap in the sibling checkouts: the LSP returns
  `{success:false}` without a reason for an existing destination or file
  creation failure, and the extension displays a generic message. The
  temporary LSP candidate adds an `error` string for these cases, while its
  extension candidate displays that detail. Tests cover an existing path, but
  these changes have not been ported to the sibling checkouts.

## Scope and Access

- The sibling `zith-lsp` checkout has changes in completion roots and
  regression tests. The sibling `zith-extension` checkout has changes in
  `vs-code/extension.js` and command/diagnostic harness tests, as well as
  pre-existing audit-note changes and a deleted integration test. Preserve
  all of these; do not clean up or overwrite them.
- Writes in this continuation were limited to `/home/diogo/Zith--` and `/tmp`.
  The current LSP binary was not copied into the extension checkout or
  installed into Code OSS. The extension checkout's packaged server binary
  has a different hash from the current LSP build; the installed Code OSS
  version was not inspected in this continuation.

## Verification Constraints

- The focused `TestProjectModuleRootCompletion` run passed all 5 tests in this
  continuation. The preceding full LSP suite passed 105 tests, including
  completion, diagnostics, code actions, and workspace symbols.
- An earlier full harness run passed all 8 test files with the then-current
  LSP build (`zith-lsp/build/zith-lsp`, SHA-256
  `7f6cbd59e37474ac096e5a6cdef0b04362256638f5ad12e35637330263bee848`).
  The latest harness run, including the did-you-mean assertion, is recorded
  under "Current Sibling Checkout Recheck" below.
- Harness build tests create `target`, `cache`, and `.zith-cache` under
  `test/integration/fixtures`; they remove only directories absent before the
  run. Run the harness in a writable copy when the checkout is read-only.
- The extension unit tests compare `vs-code/scripts/download-lsp.js` with
  `shared/scripts/download-lsp.js` using their repository-relative layout.
  Copying only `vs-code/` makes that test fail with `ENOENT`; preserve both
  sibling directories in a temporary checkout.
- `git diff --check` passed in both sibling checkouts. The packaged server
  (`vs-code/server/zith-lsp`, SHA-256
  `55a693aa98f9ac0d95a3c4370c24eb469284840abe4affb7875a4a8a397a8a4d`) differs
  from the build used by the passing harness. No VSIX rebuild/reinstall or
  post-install host test was performed in this continuation.

## Follow-up Evidence: 2026-12-31

- The runtime probe with `src_dir = ["src"]` and public
  `src/lib/symbols.zithm::ProjectOnlySymbol` returns no inline completion
  items against the current sibling build. Only the isolated candidate changes
  `StdlibSymbolIndex::buildIndex` to include roots from
  `projectImportCompletionRootsFor`, then uses analyzed public symbols and
  selective import edits. `workspace/symbol` remains a separate feature.
- A nested-file regression now checks `src/net/http.zithm`: path completion
  offers `app` and a direct dependency `log`, and `zith.check` accepts
  `import app/widgets/panel` plus `import log`. This contradicts the older
  2026-12-28 finding that this nested import was rejected; correct that audit
  text before treating it as current behavior.
- In an isolated copy, `zith.new` now returns a readable `error` for an
  existing destination or failed project-file creation, and the extension
  displays that reason with a generic fallback for older servers. The new LSP
  regression and extension harness test passed. These edits remain under
  `/tmp/zith-project-error.vRL7nx`; neither sibling checkout was changed.
- `npm test` in the isolated extension copy passed: 17 downloader checks,
  5 helper checks, and all 8 harness test files. This harness exercises client
  behavior with a VS Code stub; it does not replace the real VS Code host test.
- The fresh optimized LSP binary reproducibly crashed on `zith.build` in
  `llvm::X86GenSubtargetInfo` / `llvm::X86ReadAdvanceTable`, reached from
  `CodeGen::emitObject`. Read-only core analysis found the instruction pointer
  in `.rodata` at `X86ReadAdvanceTable`. In the linked executable, the
  `X86GenSubtargetInfo` constructor contains direct calls into that data
  symbol; the matching `X86Subtarget.cpp.o` in LLVM 23.1.4's static archive
  instead has GOT loads for its table arguments and a call relocation to
  `MCSubtargetInfo`. The link used Clang 23.1.4, `-O3`, static LLVM 23.1.4
  archives, and system GNU ld 2.44. Relinking the same generated command with
  `--no-relax` produced the expected GOT loads and a call to
  `TargetSubtargetInfo` in the same constructor. This makes GNU ld relaxation
  the leading cause, but the alternate binary was not executed, so runtime
  recovery is not verified. The older harness binary has no X86 codegen
  symbols, so it is not a valid control for this native-codegen path. Both
  ASan+UBSan Debug and Release builds passed the triggering test without a
  sanitizer report. Keep the default optimized link unresolved and do not
  install either binary.
- cppcheck reported no project finding after suppressing its parsing error in
  the external toml++ preprocessor macro. clang-tidy emitted no diagnostic in
  the changed `zith.new` lines; its broad pass produced unrelated project and
  dependency warnings.

## Run Task Lifecycle: 2026-12-31

- `ProcessRunner::start` waits until the child starts, not until it emits output
  or exits. The worker can therefore send `zith/processExit` before the
  `workspace/executeCommand` response for `zith.run`.
- The extension previously stored one task ID and a separate counter. A fast
  exit before the response could be dropped before the output state existed,
  then the response left the status bar stuck on “running”. Two overlapping
  runs could also leave the count nonzero after both tasks exited.
- In the isolated extension copy, run state now tracks active task IDs, pending
  run responses, and exits received before their matching response. The
  harness exposes status-bar visibility and checks both timing orders and two
  concurrent tasks.
- Both regressions failed against the previous extension code and passed after
  the fix. The complete extension suite passed again: 17 downloader checks,
  5 helper checks, and all 8 harness files. The focused LSP diagnostics,
  project auto-import completion, and code-action classes passed 15 tests.
- These changes remain in `/tmp/zith-project-error.vRL7nx/multi-root-vs-code`.
  No sibling checkout was modified and no VS Code extension was installed.

## Diagnostic Range Audit: 2026-12-31

- The active diagnostic publisher is
  `LspServer::publishDiagnosticsFromSession` in
  `zith-lsp/src/lsp/lsp-server.cpp`. Compiler spans from the source catalog
  flow through `spanToPos`/`spanToEndPos` and `textSpanToLineCol`, which uses
  `LineIndex::positionAtByteOffset` to produce LSP UTF-16 positions.
- Frontend snapshot diagnostics also use `textSpanToLineCol`. By contrast,
  `zith-lsp/src/lsp/lsp-diagnostics.cpp::publishDiagnostics` has no call site
  in `src/`; its `zithc_offset_to_position` byte-column conversion is not the
  active `textDocument/publishDiagnostics` path. Do not patch this unused
  helper as an LSP behavior fix without first connecting it to a caller.
- A new `TestDiagnostics` regression with an emoji before `hepler()` passed
  against a fresh binary built from the temporary LSP mirror. Runtime probes
  for emoji, `é`, and CJK text also matched UTF-16 columns. The full
  `TestDiagnostics` class passed 6/6. No C++ change was warranted.
- Clang 23 initially stopped the isolated build because the main checkout's
  `src/cc/driver.cpp` triggered `-Wlifetime-safety-invalidation` under
  `-Werror`. Adding `-Wno-error=lifetime-safety-invalidation` only to the
  temporary build tree allowed the LSP target to build; no compiler source or
  persistent project flags were changed.

## Current Sibling Checkout Recheck: 2026-12-31

- The temporary audit mirror is not identical to the current sibling
  checkouts. In `/home/diogo/zith-lsp`, `StdlibSymbolIndex` still indexes only
  the stdlib, and completion calls `ensureStdlibIndex()`. Project-source
  auto-import from `src_dir` and dependencies is therefore verified only in
  the temporary mirror, not in the sibling checkout.
- The extension checkout also differs from the temporary copy. Its current
  `zith.new` handler does not display server-provided failure reasons or pass
  the selected workspace root. Its run-task state still uses a single task ID
  and counter, unlike the temporary copy's race-safe task set.
- Both sibling repositories have uncommitted user changes. No files in either
  checkout were edited. The temporary copies are not a substitute for applying
  and validating changes against those current worktrees.
- A stale-build invocation initially failed 9 of 116 LSP tests. The test
  helper's `ZITH_LSP_BIN` default selected `lsp-full/build/zith-lsp`
  (SHA-256 `7f6cbd59e37474ac096e5a6cdef0b04362256638f5ad12e35637330263bee848`).
  Setting it to the fresh temporary build
  (`61338e6e94efaf89b5c9ed357ae9ce1a5cc2e62e19fee71c2bba2c920e2caf69`)
  passed all 116 tests with 1 skipped.
- Re-running all 8 extension harness files in a temporary clone containing
  that fresh server passed. The real Code OSS Extension Host smoke test also
  passed against that temporary clone using `--extensionDevelopmentPath`;
  it did not install or replace the user's extension.
- The installed Code OSS extension remains uninspected and unchanged. Do not
  install or modify either sibling checkout without explicit authorization.
- A direct differential probe against the actual sibling build
  (`/home/diogo/zith-lsp/build/zith-lsp`, SHA-256
  `7f6cbd59e37474ac096e5a6cdef0b04362256638f5ad12e35637330263bee848`)
  passed all 6 `TestProjectModuleRootCompletion` tests, confirming `src_dir`,
  nested import paths, and direct-dependency path suggestions.
- The added
  `TestProjectAutoImportCompletion.test_public_symbol_from_nested_custom_src_dir_is_suggested`
  failed against that actual build with an empty completion result, then
  passed against the temporary implementation build (SHA-256
  `61338e6e94efaf89b5c9ed357ae9ce1a5cc2e62e19fee71c2bba2c920e2caf69`).
  This is direct runtime evidence that project source auto-import is missing
  from the current sibling checkout and works in the tested temporary copy.
- Latest focused comparison: all 6
  `TestProjectModuleRootCompletion` tests pass against both the current sibling
  binary and the temporary binary. In `TestProjectAutoImportCompletion`, 5
  behavior tests fail against the sibling binary (project `src_dir`, source
  invalidation, manifest invalidation, lockfile invalidation, and direct
  dependency symbols); the private-symbol suppression test passes because
  neither private symbol is offered. All 6 pass against the temporary binary.
- The current extension checkout's packaged server
  (`vs-code/server/zith-lsp`, SHA-256
  `55a693aa98f9ac0d95a3c4370c24eb469284840abe4affb7875a4a8a397a8a4d`)
  does not publish `diagnostic.data.suggestions`; the new diagnostics harness
  assertion fails against it. `npm run test:harness` in the actual checkout
  also hits read-only fixture output paths. In a `/tmp` copy of the current
  extension checkout, paired with the temporary LSP binary, all harness files
  pass (8/8). Full `npm test` passes there as well: 17 downloader tests, 5
  project-helper tests, and all 8 harness files.
- The temporary verification copy includes both `vs-code/` and `shared/`,
  because the downloader unit test compares files across those sibling
  directories. Both sibling checkouts' current diffs pass `git diff --check`.
- A separate temporary extension candidate with multi-root folder selection,
  fast-exit/concurrent-run state tracking, and reason-bearing `zith.new`
  failures also passes full `npm test` (17 downloader, 5 helper, 8 harness
  files) when paired with the temporary LSP build. This is candidate evidence,
  not a change applied to the sibling checkout.
- No source in either sibling checkout was edited, no VSIX was installed, and
  no Code OSS extension was replaced. The user has not yet authorized writes
  to those checkouts or the installed extension.

## Continuation Recheck: 2026-12-31

- Revalidated the current LSP binary at
  `/home/diogo/zith-lsp/build/zith-lsp`
  (SHA-256 `7f6cbd59e37474ac096e5a6cdef0b04362256638f5ad12e35637330263bee848`).
  Against it, `TestProjectAutoImportCompletion` fails 5 of 6 cases: custom
  `src_dir`, source invalidation, manifest invalidation, lockfile invalidation,
  and direct-dependency symbols. Private-symbol suppression passes.
- Revalidated the isolated candidate binary
  `/tmp/zith-project-error.vRL7nx/multi-root-vs-code/server/zith-lsp`
  (SHA-256 `61338e6e94efaf89b5c9ed357ae9ce1a5cc2e62e19fee71c2bba2c920e2caf69`).
  The 30 focused LSP tests covering project symbol/path completion, diagnostic
  ranges, custom commands, and multi-root project creation pass.
- `npm test` passes in the isolated multi-root extension candidate: 17
  downloader checks, 5 project-helper checks, and all 8 harness files.
  Regressions cover fast process exit before the command response and two
  concurrent run tasks.
- Current `zith.new` returns `success: false` without an `error` for an
  existing destination or failed project-file creation. The extension then
  shows only a generic creation failure. The candidate server supplies the
  reason and accepts an optional workspace-folder URI only when it matches an
  initialized workspace folder. The extension picker sends the selected URI
  and retains the legacy one-argument behavior.
- Current run tracking stores one `taskId` and a separate count. The isolated
  candidate tracks active IDs and exits received before request responses.
  Its harness verifies both timing orders and overlapping tasks.
- On a build without LLVM, `warnIfCodegenUnavailable()` sends both
  `zith/codegenStatus` and `window/showMessage`. The current extension also
  displays the custom notification and a command-result warning, which can
  duplicate the server warning. The candidate relies on the standard LSP
  message and avoids the extra command warning.
- The host smoke test timed out inside the sandbox without writing its done
  marker. Re-running it outside the sandbox with its isolated `/tmp` profile
  passed with `done marker: ok`; no VSIX installation or replacement occurred.
- The LSP and extension sibling checkouts remain unchanged by this
  continuation. Their working-tree edits remain present. Applying the
  candidate changes there and reinstalling still require the user's explicit
  authorization for those external writes.

## VSIX Candidate Packaging: 2026-12-31

- VSCE 2.15.0 reports a misleading missing `extension/extension.js` error
  when run inside the sandbox with dependency collection enabled. The
  collection is empty because the sandbox denies Node's child-process shell
  launch with `EPERM`. Running the same packaging command outside the sandbox
  with an npm cache under `/tmp` succeeds.
- A diagnostic package made with `--no-dependencies` is not installable for
  runtime testing because it omits `node_modules/vscode-languageclient`.
  Inspection also found `.opencode` logs and index metadata in that package.
- In the isolated candidate only, `.vscodeignore` now excludes `.opencode/**`.
  The full VSIX contains 376 files (2.46 MB), including `extension.js`,
  `server/zith-lsp`, and the production `vscode-languageclient` dependency.
  Archive inspection found no `.opencode`, test, cache, or target entries.
- The real Code OSS Extension Host smoke test passed against that packaged
  VSIX using an isolated profile under `/tmp` (`Done marker: ok`). The
  installed user extension and both sibling checkouts remain unchanged.

## Continuation Recheck: 2026-12-31

- The current LSP test sources match the sibling checkout by SHA-256. All 105
  tests passed against `/home/diogo/zith-lsp/build/zith-lsp`
  (`7f6cbd59…`) with `agent-run -c 0`, with no skip. A preceding capped full
  run used a different `/tmp` binary (`3014229a…`) and failed the stdlib
  completion timing assertion; the isolated timing test passed against the
  actual sibling binary under `-c 50` in 1.281 s.
- The current extension files used for the harness matched the sibling
  checkout by SHA-256. `npm test` passed 17 downloader tests, 5 project-helper
  tests, and all 8 harness files. The isolated Code OSS Extension Host smoke
  test also passed (`Done marker: ok`); no extension was installed.
- The fresh experimental LSP binary (`61338e6e…`) passed 116 integration tests
  with one stdlib-fixture skip. Its six project auto-import tests cover nested
  custom `src_dir`, public/private visibility, direct dependencies, and
  invalidation on disk-source, manifest, and lockfile changes.
- A new exploratory test against that binary failed: after indexing a public
  project symbol, `didOpen` of another source file with an unsaved public
  declaration did not update auto-import suggestions. The candidate updates
  frontend overlays on `didOpen`/`didChange`, but invalidates the symbol index
  only from `workspace/didChangeWatchedFiles`. Any integration needs a
  regression and an invalidation strategy that does not rebuild the full
  project index on every keystroke.
- The same experimental server replaces the frontend context after project
  metadata changes and starts another warmup thread. Those threads accumulate
  in `frontend_warmup_threads_` and are joined only at server destruction;
  coalesce or bound this lifecycle before integrating metadata refresh.
- The candidate source copy's `build/zith-lsp` predates its sources and has no
  CMake cache; using it caused false test failures. The fresh candidate binary
  must be selected with `ZITH_LSP_BIN`. Configuring that source copy also
  requires an explicit valid `ZITHC_SOURCE_DIR`; its default expects a sibling
  checkout named `Zith`.
- In the current server, `warnIfCodegenUnavailable()` sends both
  `zith/codegenStatus` and `window/showMessage`; the current extension handles
  the custom notification and also displays command-result warnings. This
  duplicates the warning on build/run and is not covered by the current
  single-notification harness test.
- The current `zith.new` server response omits an error reason for existing
  destinations and file-creation failures, so the extension can only show a
  generic failure. A reason-bearing response and user-facing fallback remain
  unintegrated. The current extension also sends no selected workspace-folder
  URI, so multi-root project creation remains tied to the server's primary
  root; the candidate has explicit workspace-folder selection and validation.

## Focused Follow-up: 2026-12-31

- Re-ran the six project auto-import regressions against
  `/tmp/zith-project-error.vRL7nx/lsp-full-build/zith-lsp`
  (SHA-256 `744120d0…`); all six passed. They cover nested custom `src_dir`,
  private-symbol filtering, direct-only dependencies, and disk/manifest/
  lockfile invalidation.
- Re-ran `test_open_source_overlay_updates_project_symbol_index` against that
  same binary. The initial disk-backed symbol is suggested, but a public
  declaration added by `didOpen` to an already indexed module is not; the
  completion response is empty. This isolates the defect to stale cached
  project symbols after unsaved source overlays.
- The source-copy `build/zith-lsp` is stale for this experiment: its SHA-256
  matches the current sibling baseline (`7f6cbd59…`). Pointing the test at it
  fails before the overlay assertion because it does not implement project
  auto-import. Use the separately built `lsp-full-build/zith-lsp` for
  candidate verification.
- The full suite against the `lsp-full-build/zith-lsp` candidate ran 117 tests,
  with one skip and four failures. Besides the unsaved-overlay regression,
  `test_zith_build_links_artifact`, `test_zith_run_streams_output_and_exit`,
  and `test_zith_stop_terminates_running_task` timed out waiting for the
  `zith.build` response. The isolated build test reproduces the timeout in
  5.007 s. The same three tests pass against the current sibling server in
  0.208 s total; the candidate is not integration-ready, and the cause of
  these command-path regressions remains unlocalized.
- The command fixture explicitly sets `warmupStdlib: false`, ruling out
  startup warmup as the direct explanation. A traced candidate request emits
  progress creation, `begin`, and `Compiling`, then returns no response within
  12 s. A comparable minimal project builds through the current `zithc` CLI in
  0.2 s. The candidate CMake cache uses the LLVM 23 toolchain while the current
  sibling LSP build uses LLVM 21; this is a material environment difference,
  but its causal role is unproven.
- The extension harness is useful for deterministic command/UI and protocol
  handler tests, and its full suite plus the isolated Extension Host smoke
  passed in the prior recheck. Its `zith/codegenStatus` test verifies one
  notification warning, while command tests verify build/run outcomes
  separately; there is no assertion for the combined startup-plus-command
  flow, so it did not catch duplicate LLVM warnings.
- The current `zith.new` harness covers no-workspace and request-rejection
  paths, but not server results with `success: false` and a reason, nor
  multi-root destination selection. The server's missing failure reason and
  the extension's primary-root behavior remain source-confirmed gaps.

## Installed Extension and Harness Recheck: 2026-12-31

- `code-oss --list-extensions --show-versions` reports
  `abovehaze.zith-language@0.4.0`. It emits an `EROFS` warning while trying to
  create a log directory, but still returns the extension list.
- The installed `extension.js` hash is
  `aae6c0ebdec8f80399666e8df13eeebf211c9fa3b4e6c35e224b9a3b6e7d5da7`, while
  the current checkout's file is
  `a0c570f8eb0d8677353803f9c3f26ade006fd76fe40f7e730458915b0f23f4b2`.
  The installed server hash is `7f6cbd59e37474ac096e5a6cdef0b04362256638f5ad12e35637330263bee848`,
  matching the current LSP build. The checkout's packaged server hash remains
  `55a693aa98f9ac0d95a3c4370c24eb469284840abe4affb7875a4a8a397a8a4d`.
  No installed files were changed.
- A fresh copy of the current extension checkout failed only
  `diagnostics.test.js` when run with its packaged server. The harness's
  `extension-env.js` hardcodes `server/zith-lsp`, so setting `ZITH_LSP_BIN`
  does not select another binary. Replacing the binary only in the `/tmp` copy
  with the current LSP build made the complete `npm test` pass: 17 downloader
  tests, 5 helper tests, and all 8 harness files.
- The harness was useful for isolating the diagnostic mismatch to the server
  binary paired with the extension. Its fixed binary path is a reproducibility
  gap; add an explicit test-only override when the extension checkout can be
  edited. The VS Code host installation remains stale relative to the current
  extension source, and reinstalling still requires explicit authorization.

## Candidate Multi-Root and Symbol-Kind Probe: 2026-12-31

- A live probe against candidate LSP binary
  `744120d0f7ce54559d255a709088b81dbefa3f4fe122cecff6a2cff2f970f8ae`
  configured two project roots, `src` and `extra`. Completion returned public
  symbols from both roots with the expected selective-import edits.
- With the same public function name and signature in both roots, completion
  returned two entries with identical labels. Their `detail` values and edits
  identify the `alpha` and `beta` modules. After importing `Twin` from `alpha`,
  neither unqualified candidate remained, which matches name-based visibility.
- A second live probe confirmed project auto-import items for public functions,
  structs, enums, and unions, each with an LSP completion kind and a selective
  import edit. The current sibling server still does not implement project
  auto-import, so these results apply only to the candidate.

## Stop Command Feedback: 2026-12-31

- The current LSP implements `zith.stop` as
  `{ "stopped": process_runner_.stop(task_id) }`. `ProcessRunner::stop`
  documents `false` when it finds no matching task.
- The extension displays feedback only for `result.stopped === true`. If it
  sends a stale task id and receives `false`, the command silently does
  nothing. This can be confusing around an already-exited task, especially
  because the extension tracks only one task id.
- Existing extension coverage checks the early warning when no task id is
  tracked. The LSP integration test checks only the successful stop path. A
  temporary harness probe with a tracked task and `{stopped:false}` confirmed
  that no info, warning, or error message is added.

## Project Creation Failure Detail: 2026-12-31

- `LspServer::onExecuteCommand` returns `{success:false, rootUri}` when the
  destination already exists or a generated file cannot be opened. Exceptions
  return an LSP error containing `error.what()`, so the extension can show a
  reason only for the exception path.
- A live protocol probe against the current `zith-lsp/build/zith-lsp`
  reproduced the existing-destination case and returned
  `{rootUri: "file:///tmp/.../exists", success: false}` with no failure reason.
- The `zith.new` command replaces every unsuccessful result with
  `Zith project creation failed.`. The harness test covers a thrown request
  error, not a `{success:false}` response. `TestCustomCommands` covers project
  creation success but has no expected-failure test.
- This is a response-contract gap across the LSP and extension. Include a
  stable failure reason in unsuccessful results, display it in VS Code, and
  test at least the existing-destination case. No sibling checkout was edited.

## Project Auto-Import Overlay Follow-Up: 2026-12-31

- The candidate binary
  `744120d0f7ce54559d255a709088b81dbefa3f4fe122cecff6a2cff2f970f8ae`
  passed the nested `src_dir` symbol test. With that binary selected
  explicitly, `TestProjectModuleRootCompletion` and
  `TestProjectAutoImportCompletion` ran 13 tests: 12 passed and only the
  unsaved source-overlay update failed.
- The explicit `ZITH_LSP_BIN` matters in this candidate. Its test helper
  otherwise selects `lsp-full/build/zith-lsp`, which is not the
  `lsp-full-build/zith-lsp` candidate under test. The first failure using the
  implicit binary was therefore not evidence against the candidate.
- Running the same nested-`src_dir` test against the current
  `zith-lsp/build/zith-lsp` returned no completion items. The candidate
  recommendation path is not integrated into the current server.
- In the candidate, `onDidOpen` and `onDidChange` set the `FrontendContext`
  overlay and invalidate frontend sessions, but do not invalidate the separate
  symbol-index generation. `onDidClose` removes the overlay without
  invalidating that index either. `ensureSymbolIndex` reuses the cached index
  until its generation changes, which explains why completion after an
  unsaved change retains stale candidates.
- At this stage, the close-after-overlay case had not been tested. Index
  invalidation also needs a performance design: rebuilding the full source
  index for every edit could make completion latency depend on project size.

## Overlay Invalidation Prototype: 2026-12-31

- In the isolated `/tmp` candidate only, a completion regression now verifies
  that opening a source overlay replaces the on-disk symbol and closing it
  restores the disk symbol. With close invalidation absent, it failed and
  returned only `ProjectOnlyOverlaySymbol`; adding index invalidation on
  `didClose` made it pass.
- The scratch change also invalidates the symbol index on `didOpen` and
  `didChange`. The candidate rebuilt successfully, and the combined project
  module-root and auto-import suites passed all 14 tests. The resulting
  candidate binary hash is
  `e0b8370adeb6af71df30266cf1c1c8719af712059aa8221315afa9f24652273f`.
- This matches ADR 0002's editor-overlay contract, but the prototype
  invalidates a combined project and stdlib index for source-document events.
  It could rebuild the whole index after each edit. No large-workspace latency
  measurement was made, so this is not ready to transplant into the LSP
  checkout.
- Static analysis was inconclusive for this out-of-tree candidate:
  `cpp_check` selected an unrelated compile command from the main workspace
  and failed while expanding a toml++ macro. The `cpp_tidy` report included
  broad findings from unrelated headers. The candidate build and focused
  protocol tests are the applicable verification so far.

## Extension Harness Follow-Up: 2026-12-31

- The previous `npm test` result was re-run after the final command and
  notification changes. With
  `ZITH_LSP_BIN=/tmp/zith-project-error.vRL7nx/lsp-full/build-validation/zith-lsp`,
  all 17 downloader checks, 5 project/helper checks, and all 8 harness groups
  pass.
- The harness now accepts an explicitly selected test server binary. Its
  end-to-end completion test creates temporary projects with
  `[paths].src_dir = ["app"]` and with no `src_dir` (the conventional `src/`
  fallback). Through the registered VS Code completion provider, each case
  verifies a public symbol in a nested module receives the correct selective
  import and a private symbol is absent. The 21-test feature harness passes
  against the explicit candidate LSP.
- Against the same explicit LSP binary, the focused project-root and project
  auto-import suites pass 16 tests. Coverage includes nested imports that pass
  `zith.check`, missing and multiple `src_dir` roots, direct versus transitive
  dependencies, and disk, manifest, lockfile, and open-document-overlay
  invalidation. The 6 diagnostic protocol tests also pass, including UTF-16
  ranges and diagnostic clearing.
- The same VS Code completion-provider test fails when pointed at the
  extension package's bundled `server/zith-lsp`: it returns no project
  completion items. That binary hashes to
  `7f6cbd59e37474ac096e5a6cdef0b04362256638f5ad12e35637330263bee848`, while
  the candidate that passes hashes to
  `77a358e7714f22219a76394a11a7595e789971adeaad997744f2e3d90e9d0707`.
  This independently confirms that candidate success does not describe the
  bundled server.
- A combined failure response (`success: false`, `codegenAvailable: false`)
  previously produced two popups, including one claiming the build completed.
  The extension candidate now presents one accurate error with the Problems
  action. Its exact-message regression passes.
- `vscode-languageclient` already translates the server's standard
  `window/showMessage` warning into a VS Code warning popup. Logging the
  parallel `zith/codegenStatus` notification to the `Zith LSP` output channel
  avoids adding a second popup. The custom notification also no longer calls
  `OutputChannel.show`, so it does not open or focus the output panel by itself.
  Notification tests simulate the standard warning and confirm the custom
  status adds no further warning or panel reveal.
- `node --check` for changed JavaScript and `git diff --check` pass. All work
  remains in isolated candidate directories; no sibling checkout was modified
  and no VS Code extension was installed.
- Remaining: integrate the tested LSP candidate into the actual sibling
  checkouts only after explicit authorization. Do not overwrite their local
  changes or install into the normal VS Code profile.

## Candidate Package Recheck: 2026-12-31

- The earlier successful smoke used extension source hash
  `c9db2edc502e5a78d537497fb73b04933be2cf50a2e7e80bab914a178dd30a5f` with
  the candidate LSP hash `77a358e7714f22219a76394a11a7595e789971adeaad997744f2e3d90e9d0707`.
  It verified project auto-import behavior, but not the newest extension
  source.
- In the isolated extension candidate, the server binary was replaced with
  that tested candidate build. `npm test` then passed 17 downloader checks, 5
  helper checks, and all 8 harness files. The legacy-server fallback test for
  `zith.new` now stubs a failure response without `error`; the current
  candidate LSP returns an explicit existing-destination reason instead.
- VSCE packaging inside the sandbox reported a missing entrypoint. The same
  command outside the sandbox produced a 376-file, 4.37 MB VSIX containing
  `vscode-languageclient`. The archive passed `unzip -tqq`.
- The generated VSIX contains extension source hash
  `79939f93d263a62d08a0dfd12e64affc453d6fa4b91ff764e7c26add5927016b` and LSP
  hash `77a358e7714f22219a76394a11a7595e789971adeaad997744f2e3d90e9d0707`.
  The real Code OSS Extension Host smoke passed with marker
  `ok 2026-12-31T23:52:19.695Z` in an isolated `/tmp` profile.
- The latest package and host smoke remain temporary audit artifacts. Neither
  sibling checkout nor the normal VS Code profile was changed, and no release
  was published.

## Current Checkout Verification: 2027-01-01

- The LSP checkout now contains the merged project auto-import implementation
  and commit `5f65a32`, which adds project completion regressions for struct,
  enum, and type-alias kinds, overloaded functions, and same-name functions in
  multiple `src_dir` roots. The extension checkout is at merge commit
  `391daf4`. Both sibling checkouts were clean after the test commit.
- Against build `cb726146`, the focused LSP module-root, project auto-import,
  diagnostics, and code-action suites pass 21 tests. A 100-file project
  measured 21.8 ms warm completion p50 and 22.8 ms p95.
- The current extension source passes `npm test` in the isolated checkout:
  all unit checks and all 119 harness tests pass against build `cb726146`.
  Runtime probes confirm project auto-import preserves struct, enum, and
  alias completion kinds, distinct overload signatures, and import routes
  from multiple source roots.
- The server bundled in the extension checkout remains a different binary.
  Its SHA-256 is `55a693aa98f9ac0d95a3c4370c24eb469284840abe4affb7875a4a8a397a8a4d`,
  versus `cb726146c0715ca2ec8e27842e38854212a2b13e086f369429c8332786c662f4`
  for the passing build. The extension harness against the bundled binary
  passes 116 of 119 tests. The failures are project auto-import from custom
  `src_dir`, direct-dependency symbol completion, and diagnostic suggestion
  metadata. This confirms that source behavior is verified while the shipped
  binary is stale.
- In a disposable checkout where `node_modules` is a symlink, Node keys
  `require.cache` by the real dependency path. The harness cache-reset prefix
  must use `fs.realpathSync` there or later test environments retain the first
  VS Code stub. This was a test-environment workaround only and was not
  applied to the extension checkout.
- A temporary VSIX was built with the current extension source and LSP build
  `cb726146`. `unzip -tqq` passed, and the VSIX Extension Host smoke passed in
  an isolated `/tmp` profile with marker `ok 2027-01-01T16:05:36.931Z`.
  The host reported `sentBeforeDiagnostics=false`,
  `diagnosticsAtResponse=true`, and `hasSymbol=true`. The test records timing
  but does not assert pre-diagnostic completion. An earlier run observed the
  opposite order, so only symbol availability is established.
- The actual extension checkout still bundles the stale LSP binary described
  above. Replacing it and rebuilding the checkout's package needs explicit
  authorization. The normal VS Code profile remains untouched.

## Post-Copy Verification: 2027-01-01

- With explicit authorization, the extension checkout's `vs-code/server/zith-lsp`
  was replaced by build `cb726146`. Its SHA-256 is now
  `cb726146c0715ca2ec8e27842e38854212a2b13e086f369429c8332786c662f4`.
- `npm test` passed in the actual extension checkout with
  `ZITH_TEST_SERVER_DIR` pointing to its bundled `server` directory: 17
  downloader checks, 5 project-helper checks, 1 problem-matcher check, 6
  smoke-runner cleanup checks, and all 119 integration harness tests.
- The VSIX built from the current extension source and this LSP build passed
  archive validation and a real Code OSS Extension Host smoke test in an
  isolated `/tmp` profile. The user's normal VS Code profile was not changed.
- The previous bundled LSP binary was overwritten without creating the
  `/tmp` backup that the copy plan had intended.
- LSP commit `5f65a32` and extension merge commit `391daf4` are present in
  their respective clean checkouts. No release was published.
