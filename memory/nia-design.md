# NIA Design Criteria

Current design criteria for the future Zith NIA. NIA's main practical goal is
to provide numeric facts that let RRA prove array, slice, and access-range
disjointness. This note guides design and evaluation. It is not a finalized
specification or evidence that a performance bottleneck exists.

## Criteria

- Optimize for obligations real Zith consumers need, especially RRA range and
  disjointness queries. Numeric predicates such as `x > 5` become diagnostic
  obligations when required by a contract or consumer, not merely because the
  expression appears in source.
- Make failed proofs actionable and local. Report the requested property and
  source location, then distinguish a counterexample or refutation from an
  inconclusive analysis. Where possible, explain whether the cause was a
  missing premise, lost precision at a join, invalidation by a write,
  unsupported reasoning, or an exhausted budget.
- Preserve the result distinction in [the NIA draft](../docs/nia-spec.md):
  `True`, `False`, `Maybe`, and `Unknown` have different meanings. `Unknown`
  is never proof. Keep the relevant runtime check when an optimization cannot
  be justified, and reject an explicit contract that the analysis cannot
  establish.
- Treat explainability as an interface requirement, not as a presumption
  against SMT. Evaluate any solver by whether its obligations and evidence can
  be mapped back to the source-level property and a useful reason for failure.
- Model Zith's `state` transitions as control-flow edges. Ordinary recursion
  is forbidden in the intended language, but `jump` can form cycles. Analyze
  those cycles and their fixpoints directly, without enumerating executions
  or requiring users to hand-write dense state machines for the analyzer.
- Establish whether cache, alternative expansion, joins, or merges are actual
  costs before optimizing them. Measure narrow and wide workloads separately,
  including cases that favor shared-premise reuse and cases with independent
  alternatives. Record work counters as well as repeated timings, with the
  benchmark wrapper configured not to impose a severe CPU cap.
- Do not claim a better asymptotic bound from caching or shared-premise
  grouping alone. Judge optimizations against representative Zith workloads
  and retain the straightforward design unless measurements show meaningful
  benefit.

The workload matrix, counters, and budget questions are detailed in
[`docs/research/nia-approaches.md`](../docs/research/nia-approaches.md).
The normative draft remains [`docs/nia-spec.md`](../docs/nia-spec.md).
