# A Mutating Method Receiver On `it` Silently Drops The Mutation In `also`

An `also` stage observes the pipeline value read-only: `it` may only reach
read-only `view` parameters. The rule was enforced for explicit arguments
(`also observe(it)`), but not for the implicit method receiver, so
`also { it.bump(); }` accepted a mutating `self` receiver (`self: lend Buf`),
resolved it as a temporary borrow and dropped the mutation with no diagnostic.

The receiver of `it.method()` now follows the same stage rule as an explicit
argument: an `also` stage rejects a mutating receiver with the existing
`E4005` message, while a bare read-only `self` or `self: view T` remains
allowed. In a consuming `|>` stage the mutating receiver is legal because `it`
has been transferred into the stage.

## Probes

```sh
./build/zithc --no-cache check a_also.zithm   # E4005, mutating receiver rejected
./build/zithc --no-cache check b_view.zithm   # ok, read-only view receiver
./build/zithc --no-cache run   c_pipe.zithm   # exit 1, `|>` mutates the transferred value
```

| File | Stage | Receiver | Expected |
| --- | --- | --- | --- |
| `a_also.zithm` | `also` | `self: lend Buf` | `E4005` |
| `b_view.zithm` | `also` | `self: view Buf` | ok |
| `c_pipe.zithm` | `|>` | `self: lend Buf` | exit 1 |
