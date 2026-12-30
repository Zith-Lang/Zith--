# Imported Generic Trait Bound Reproducer

Date: 2026-12-23

This minimal two-module runtime probe distinguishes direct imports from an
alias-qualified generic trait bound. The sources are
[`lib.zithm`](imported-generic-trait-alias/lib.zithm), [`main-direct.zithm`](imported-generic-trait-alias/main-direct.zithm), and
[`main-alias.zithm`](imported-generic-trait-alias/main-alias.zithm). It is a local reproduction, not yet a
registered regression test or evidence from an approved beta candidate.

## Direct Import

Command:

```sh
agent-run -t 30 -c 50 -- ./build/zithc run --no-cache \
  docs/research/reproducers/imported-generic-trait-alias/main-direct.zithm
```

Result: exit code `0`.

## Alias-Qualified Import

Command:

```sh
agent-run -t 30 -c 50 -- ./build/zithc run --no-cache \
  docs/research/reproducers/imported-generic-trait-alias/main-alias.zithm
```

Result: compilation fails with `E2001` at `cv.Convert` ("qualified type
names no public type in its module"), followed by `E3009` for `Number` against
the error bound. The second diagnostic is downstream of the failed trait
resolution.

The space between the two closing angle brackets in `Convert<i32> >` is
required by this parser; without it, the adjacent `>>` is read as one token
and parsing fails before reaching the name-resolution case.

## Beta Disposition

The direct-import pass does not establish that the alias-qualified spelling
works. Recheck this reproducer against the approved candidate and decide
whether alias-qualified trait bounds are part of an advertised beta route.
If retained, add both cases to a focused regression and preserve the passing
direct-import case. If excluded, document that boundary before publication.
