# Local Package Resolution and Artifact Cache

Status: accepted

The Zith-- MVP consumes named, versioned packages from local paths. Package
identity uses the required non-empty strings `[project].name` and
`[project].version`, with versions treated as opaque identifiers. The
`[dependencies]` table maps each declared package name to a relative local path,
and `[package].module_root` optionally selects the package's module root
(default `src`). `deps resolve` records the transitive graph, resolved paths,
and manifest fingerprints in a versioned project lockfile while leaving source
contents live. `check` and `build` require a valid lockfile and never resolve
implicitly. Distributors provide ZIRL by default, and builds fall back to
included source, storing compiled artifacts in the project-configured local or
shared cache. The MVP keeps dependency selection separate from artifact reuse,
keeps transitive dependencies private unless re-exported, rejects cycles and
conflicts involving package names or module paths, and excludes remote
registries, version ranges, aliases, multiple versions, package build scripts,
and C/CMake packages.

The project lockfile is `Zith.lock`, encoded as deterministic TOML so users can
inspect it and the compiler can reject unsupported schema versions. Format
version 1 stores the project identity and lowercase SHA-256 manifest
fingerprint, followed by sorted direct dependency names and sorted package
records. Each package record stores its identity, project-relative normalized
path, package-relative normalized module root, manifest fingerprint, and
dependency names. Relative paths keep the committed lockfile portable across
checkout locations.

The project-local package artifact cache defaults to `.zith-cache/packages/`;
a shared cache may be selected as an alternative, but is not required for the
first functional path. Artifacts explicitly produced by `publish` go under
`publish/`, separate from the disposable cache. Remote publication remains out
of scope for the MVP.

ZIRL compatibility is validated from versioned artifact metadata even though
the format is intended to remain stable across compiler versions. The metadata
must identify the ZIRL format and intermediate instruction-set version; ABI,
target, and build options participate where they affect the artifact or its
use. The exact metadata schema and compatibility rules remain to be specified.
When an artifact is incompatible, included source permits recompilation; without
source, consumption fails with an explicit diagnostic.

The frontend consumes this selection without changing import semantics. For a
project with a package manifest and a valid `Zith.lock`, the compilation session
adds each locked package's module root, and the module roots of that package's
own dependencies, to the frontend configuration. Import resolution picks the
roots of the package that owns the importing module: a module inside a package
sees its own module root and its declared dependencies, while a project module
sees only the project's direct dependencies. A package's transitive dependencies
therefore stay private until an explicit re-export decision makes them visible.
The resolved package graph (names, module roots, and dependency edges) forms part
of the frontend cache identity, so a changed graph invalidates cached artifacts.
