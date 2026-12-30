# Standard Library Listed As A Project Dependency

Status: needs-triage

Reproduction note: the probe project was in `/tmp/zprobe/own/bd` and is not kept.
The code and doc references are the durable evidence.

Register entry: [open-contract-conflicts.md](open-contract-conflicts.md).

**Question:** Is `std = "bundled"` a valid `[dependencies]` entry in `ZithProject.toml`?

**Evidence:** `docs/19-project-config.md:27-28` documents `[dependencies]` with `std = "bundled"` as the configuration. `zithc check` on a project containing that entry fails with `[error] invalid package manifest: std is bundled with the compiler and cannot be a package dependency`. `zithc deps list` on the same project prints `[ok] 1 dependencies: std = "bundled"`. `docs/plans/package-manager.md` ("Estado Atual") says the confirmed design treats `std` as part of the compiler distribution, not as a normal dependency, and that the configuration doc "será alinhada quando a implementação do gestor for integrada".

**Decision:** Owner must decide whether `std` is (a) removed from `[dependencies]` in the doc and the manifest examples, with the compiler accepting no `std` entry, or (b) accepted as a bundled marker that `check` allows. The compiler and `deps list` currently disagree with each other. No change in this entry.

**Dossier:** Probe project in `/tmp/zprobe/own/bd` (removed after the run; reproduce with a `ZithProject.toml` containing `[dependencies]` and `std = "bundled"`).
