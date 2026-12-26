# Experimental Stdlib Corpus

The `test-experiment-stdlib` CTest runs every behavior fixture under
`tests/experiment/` through the native `zithc test` command. Stage the corpus
outside the checkout because the CLI writes artifacts beside its test sources.

## Temporary Project

`zithc test <directory>` treats the argument as a project root and looks for its
configured test directory. A standalone corpus staged under a temporary root
therefore needs a `ZithProject.toml` with `[paths] test_dir = "tests"` and its
fixtures under `tests/`. Pass that project root to `zithc test`, not the nested
fixture directory.
