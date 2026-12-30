# C Runtime Surface Versus External-Call Boundary

Status: needs-triage

Reproduction note: the probes cited below were in `/tmp/zprobe/own/` and are
not kept. Reproduce with the snippets in the Evidence section; the code and doc
references are the durable evidence.

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Do calls to the `c/...` runtime surface (`from c/string`, `from c/stdlib`, `from c/io`) need the `raw` marker and emit `W2031`, like calls to functions imported from `import "file.h"`?

**Evidence:** The contract requires `raw` and `W2031` for every function imported from a C header (`docs/Zith--.md:1063-1064`, `1410`) and `impl-status.md:181` says every imported function call requires `raw`. Probes with `import "fixture.h"` match that: an unmarked call gives `E2030` and `W2031`, and a marked call gives `W2031`. A call to `strlen` through `from c/string` gives neither diagnostic, and `raw strlen` gives `E2010`. The contract's `c/...` section (`docs/Zith--.md:127-140`) describes the libc surface without saying whether it is exempt from the boundary rule.

**Decision:** Decide whether the `c/...` runtime surface is an external-call boundary. If it is, the code must require `raw` and warn for `c/...` calls, and the stdlib call sites must be updated. If it is exempt, the contract must say so and name the reason.

**Dossier:** Not yet written. Probes were run in `/tmp/zprobe/own/`.
