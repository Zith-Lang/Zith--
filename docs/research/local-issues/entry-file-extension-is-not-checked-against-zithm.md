# Entry File Extension Is Not Checked Against `.zithm`

Status: needs-triage

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** ADR-0058 and `docs/Zith--.md:1423` say `zithc` reads only `.zithm` sources. The explicit entry file on the command line is not held to that rule.

**Evidence:**

- `build/zithc --no-cache check prog.zith` on a valid program passes (`[ok] check passed`), and `run` on `prog.zith` returns the program's own exit code.
- Module resolution enforces the rule: `import helper` finds `helper.zithm` and reports `E1006` for `helper.zith`.
- `isZithmSource` (`src/support/source-extension.hpp`) is used by directory scans (`src/session/frontend-module-analysis.cpp:222`), module resolution (`:410`), `fmt` (`src/cli/cmd/fmt.cpp:41`) and `tool` (`src/cli/cmd/tool.cpp:445`). The entry file does not pass through it.
- The code comment at `src/support/source-extension.hpp:12` says the compiler "reads only `.zithm` sources".

**Reproduction:** write a valid one-function program to `prog.zith` and run `build/zithc --no-cache check prog.zith`. The probe is not kept.

**Decision:** Owner must choose one. Reject non-`.zithm` entry files, which matches ADR-0058 and the spec text. Or amend ADR-0058, `docs/Zith--.md:1423` and the comment at `src/support/source-extension.hpp:12` to say the explicit entry file may have any extension. This dossier does not choose.
