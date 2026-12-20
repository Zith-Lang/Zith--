## 9. Control Flow

> **Status:** see [impl-status.md](impl-status.md) for the current status of each control-flow
> form. `for` is the canonical loop and `while` still works but emits a deprecation warning
> (`W1008`). The legacy `~>` `when` marker still compiles but emits `W1008`, and the old
> `flow fn`/`marker`/TLS-blob model is removed.

### 9.1 Syntax Rules

Parentheses `()` are required around every control expression except when it
starts with a function call. For compatibility, `not expr` may also omit the
outer parentheses in `if`, `while`, `for`, and conditional `else`. The
condition-less infinite loop `for { ... }` needs no parentheses. A missing pair
is reported as `E1011`, with a correction showing where to add it. Logical
operators use English keywords. Bitwise operators use standard symbols
followed by `.`:

```zith
if (x > 0 and y < 10) { ... }
if isTrue() and (x > 5) { ... }
let mask = a &. b |. c ^. d;
```

Boolean negation is written as `not`. `!` is not accepted as a prefix unary
operator in this iteration and remains reserved for a future postfix form:

```zith
if (not (x > 0)) { ... }
```

### 9.2 `for`

```zith
for { ... }                                     // infinite
for (i in iterable) { @println(i); }            // array, slice, or user-defined iterator
for (i = 0), (i < 10), (i += 1) { ... }         // init / cond / step
for (v in values) { @println(v); }              // default read-only view
for (v in lend values) { v.field = 1; }          // mutable access to source elements
for (e in values.enumerate()) {                  // value plus zero-based i64 index
    @println(e.value, e.index);
}

// Destructured group with fallback
let r = for ([acc, i]: i32), (i in 0..n) { acc *= i + 1 } or 0;
```

Labels use `name: for ...` / `name: while ...` and are stored on the loop
expression. `break name;` and `continue name;` target that loop. Without a
label they target the innermost active loop. An unknown or duplicate active
label is rejected by semantic analysis. Labeled exits run cleanup for every
loop between the current innermost loop and the target:

```zith
outer: for (...) {                               // labeled loop
    for (...) {
        break outer;                             // exits the outer loop
        continue outer;                          // continues the outer loop
    }
}
```

> If the loop body may never run, its return value may be invalid. `or` can provide a fallback.

The `for-in` clause requires its parentheses. Arrays and slices iterate in
increasing index order. Their default binding is `view`, which reads the
original element without copying aggregates. Use `view` to state that mode
explicitly, `lend` to write through the binding to the original element, or
`move` to receive element values. These are local loop-binding rules, not a
general borrow checker.

`enumerate()` may appear directly as the iterable expression. The loop binding
has `value` and `index` fields, and the `i64` index starts at zero. The loop's
`view`, `lend`, or `move` mode controls access to array and slice elements.
For user-defined iterators, `value` is the value yielded by `next`, so the
default and `move` modes are supported while `view` and `lend` are rejected.
The adapter is not currently a first-class value that can be stored or
returned; uses outside the direct `for-in` source are rejected with an
unsupported-syntax diagnostic.

User-defined iterators use the duck-typed `next(self: lend Self): ?T`
protocol. Returning `null` ends iteration. `Counter` from `soon/counter` is an
example. Its `create` function accepts `start`, `limit`, `step` (default `1i64`)
and `inclusive` (default `false`); a zero step returns `null`, and a negative
step counts down. This protocol remains separate from `Contains`, which
resolves `value in rhs`.

> The init/cond/step form accepts comma-separated, parenthesized expressions, such as `for (i = 0), (i < 10), (i += 1)`, or the flat alternative `for (i = 0, i < 10, i += 1)`. The legacy tagged-union iterator result remains accepted during migration.

```zith
from soon/counter

fn main(): i64 {
    var counter = must Counter.create(0i64, 3i64);
    var total: i64 = 0i64;
    for (value in counter) {
        total = total + value;
    }
    total
}
```

The tagged-union `{ T, End }` protocol remains accepted during migration, but the optional
protocol is canonical and should be used for new iterators.

### 9.3 Pipeline (`|>` and `also`)

Pipelines are C-style and explicitly threaded. Each stage reads the current
value through `it`; there is no automatic injection, implicit argument, or
tag/`?`/`!` propagation. `x |> f(it)` is equivalent to `f(x)` except that the
source value is materialized once before the stage runs. A `|>` stage must
reference the current value exactly once on every execution path.

`also` is a side-effect stage: it may observe `it` zero or more times, keeps
the chain value unchanged, and is valid only as a chain operator. An
observation may only pass `it` to a read-only `view` parameter, and the borrow
cannot escape the stage: the borrowed value, aliases, and derived references
stay inside the stage, while independent copies of fields or computed values
may escape. `it` is valid only inside a pipeline stage.

`|>` replaces the chain value with the stage result. `also` performs a
side-effect stage and keeps the chain value unchanged, so `x also f(view it)`
returns `x`. `also` is only a chain operator, not a standalone statement. Both operators
are left-associative and have lower precedence than calls; do not use `->` for
this role.

```zith
getData() |> process(it) |> save(it);

getData()
    |> parse(it)
    |> validate(it)
    |> save(it);

// Inline side-effect: log the current value without advancing the chain.
readFile("data.bin")
    also log(view it)
    |> process_body(it);

// A block effect stage can bind locals, but must not transfer control.
readFile("data.bin")
    also { let header = parse_header(view it); validate(header); }
    |> process_body(it);
```

An `also` block discards its final value: the chain keeps the source value.
`return`, `jump`, and `break`/`continue` that would exit the stage are
rejected; `break`/`continue` aimed at loops declared inside the stage are
allowed.

`if`, `when`/`match`, and every existing `for` form can also be pipeline
stages. A consuming `|>` stage must consume `it` exactly once on every path.
Conditions may observe it before the selected branch consumes it. A `for-in`
stage consumes `it` when it transfers the iterable, independent of how often
the body runs. The stage result follows the ordinary control-expression rules,
so an effect-only `for` produces `void` rather than preserving the source.
`also` discards that result and keeps the source value. `while` is not
supported as a pipeline stage. Stages cannot contain nested pipelines, though
an independent pipeline inside a non-capturing anonymous function is allowed.
See [ADR-0070](adr/0070-control-flow-expressions-as-pipeline-stages.md) and
[impl-status.md](impl-status.md).

### 9.4 `state` Functions & State Machines

A `state` function declares one state in a machine. `dock` starts a machine and evaluates to
its eventual return value. `jump` terminates the current state and tail-calls the next state.
Every state in one machine shares the same return type, while parameter lists may differ
between states. The return type drives machine grouping. Each transition validates arity and
argument types against its individual target. LLVM `tailcc` plus `musttail` lets transitions
between different signatures still compile to direct, stackless calls.

- **`state`**: `state Name(params): ReturnType { ... }`. Each state is a normal function body
  and may use module/global state and ordinary locals.
- **`dock`**: `dock Start(args)` is an expression. It calls a state and returns the value
  produced by `return` in the final state. A computed target can be parenthesized, for example
  `dock (raw handlers[opcode])(operand)`. Checked array and slice indexing returns an optional,
  so use an explicit presence check before docking; `raw` indexing is unchecked and is only
  appropriate when the index is known to be in bounds.
- **`state(params): ReturnType` value**: a real state declaration can be stored in a value
  with the matching `state(params): ReturnType` signature, and `dock` accepts that value with
  the same argument and return-type checks as a direct state call. State values may be kept in
  an array and selected by index.
- **`jump`**: `jump Next(args);` is terminating and only valid inside a state. It may target a
  named state with a different parameter list from the same machine, and it lowers to
  `musttail tailcc` followed by `ret`. A computed state value is also accepted, for example
  `jump (raw handlers[opcode])(operand);`; its function signature must satisfy LLVM's
  `musttail` compatibility rules. This makes indexed state-table dispatch stackless too.
- **`return`**: `return value;` inside a state completes the machine and supplies the result
  to the originating `dock` call.

```zith
state Count(n: i32): i32 {
    if (n == 0) {
        return n;
    }
    jump Count(n - 1);
}

fn main(): i32 {
    let result = dock Count(3);
    return result;
}
```

Transitions never grow the stack on targets with backend `musttail` support. All states in a
machine use LLVM `tailcc`, including ordinary `dock` calls into them, so transitions between
different parameter lists keep one consistent ABI. The compiler diagnoses unsupported targets
instead of silently falling back to a marker runtime.

```zith
state Machine(n: i32): i32 {
    return n;
}

fn main(): i32 {
    let S: state(i32): i32 = Machine;
    return dock S(42);
}
```

### 9.5 Scope Cleanup (`defer`)

`defer expr;` and `defer { ... }` are implemented in Zith--.
`defer expr;` registers one cleanup expression. `defer { ... }` registers the
whole body as a cleanup-only block that does not produce a value. Statements in
a deferred body run in written order, while separate `defer` statements run in
reverse registration order when their nearest lexical block exits.

A `defer` may capture bindings declared later in the same lexical block. The
sema defers typing of the deferred body until the block's direct bindings are
known, and lowering emits deferred cleanup after those slots are created. If a
`return`, `break`, `continue`, `jump`, or nested control-flow exit before the
binding can leave the block while the capture is still uninitialized, the
compiler rejects it:

```zith
fn main(): i32 {
    defer cleanup(v);   // ok when `v` is initialized before every exit
    var v: i32 = 1;
    return 0;
}
```

- `defer expr;` registers a cleanup expression for the enclosing block.
- Expressions run when the block exits, in reverse registration order.
- They run on normal fallthrough and across `return`, `break`, `continue`, and
  `state` `jump` transitions.
- `return value;` evaluates the value first. Deferred bodies run immediately
  before the terminator.
- A `defer` body may not itself contain `return`, `break`, `continue`, or
  `jump`.

In Zith--, a `defer` emitted by a `raw macro` registers with the lexical block
containing the macro call. The expansion does not create a cleanup scope.
Repeated statements inside that deferred body run in argument order, while
separate defer registrations keep reverse registration order.

Inside a loop, cleanup runs each time the loop body exits, including a
`break` or `continue`. For Zith--, `drop` remains a reserved keyword but
automatic per-owner cleanup is not planned. Cleanup stays explicit. ADR-0055
records the accepted ownership design, and
[`defer-drop.md`](plans/defer-drop.md) preserves the superseded proposal.

### 9.6 Named Blocks and Scope Markers

A plain named block runs immediately and creates an ordinary lexical scope:

```zith
fn main() {
    setup: {
        // ordinary lexical scope
    }
}
```

The name is also a control-flow label. `break setup;` exits the named block.
Loop labels keep their existing syntax, such as `break outer;` and
`continue outer;`.

A named block prefixed with an apostrophe declares a deferred body. The
declaration does not execute the body. Each use of `'name` in expression
position evaluates it once, inline at that point:

```zith
fn showing() {
    var x: i32 = 0;
    'add_fifty: {
        x += 50;
        x
    }

    log('add_fifty); // 50
    log('add_fifty); // 100
}
```

A deferred body is not a function, closure, or callable value. There is no
value representing the body that can be stored, passed as an argument, or
coerced to a function pointer. The result of evaluating the body is an ordinary
value and can be used normally. The body cannot refer to itself recursively,
and indirect cycles between deferred bodies are rejected.

Names resolve lexically. A use must follow its declaration and remain inside
the declaration's active lexical scope. Captured bindings remain the bindings
from the declaration's scope, so repeated evaluations observe and mutate the
same external state. Bindings declared inside the body are fresh for each
evaluation. Declaring the body does not move or borrow its captures. Ownership
and borrow checks apply to every evaluation.

The body type is inferred once. Its final expression supplies the result. A
body without a final expression has type `void`. `break 'name value;` exits
the current evaluation and supplies its result, which must be compatible with
the inferred body type. `break 'name;` exits without a value and is valid only
for a `void` body. `continue 'name` is rejected. Unlabeled `break`,
`continue`, `return`, and `jump` retain the lexical context of the declaration,
not the point that uses `'name`. Each evaluation has its own `break 'name`
target and `defer` scope. Deferred cleanup runs on every exit from that
evaluation.

Inside a deferred body declared in a pipeline stage, `it` keeps the lexical
meaning it had at the declaration. A macro that duplicates a use's AST also
duplicates that evaluation.

An immediate named block may also carry a scope marker, a call to a macro
declared with `#[scope]`:

```zith
render: @scoped(renderer, log) {
    renderer.draw();
    log.write("frame");
}
```

Each marker argument must be a place-expression (a binding, a parameter, a
global, or a field) whose type implements `Scope`. A temporary is rejected.
The compiler expands the marker into one hidden `enter` per argument, left to
right, and registers the matching `leave` in reverse order through `defer`, so
the cleanup runs on every exit from the block, including `return`. The guard
bindings are hidden and hygienic. `enter` and `leave` do not fail at the
language surface.

The standard library declares the traits and the marker macro:

```zith
pub trait Guard {
    fn leave(var self): void;
}

pub trait Scope {
    fn enter(var self): dyn Guard;
}

#[scope]
pub macro scoped(resources: identifier...) { }
```

An implementation chooses its own guard type and the effect `leave` performs.
The `#[scope]` attribute is the contract: only a macro carrying it may appear
in the outer position `name: @macro(...) { }`, and no macro name is hardcoded
in the compiler. The spec names the macro `marker`, but `marker` is a reserved
keyword, so the stdlib macro is `scoped`.

The marker argument stays available to the block body only when the `Scope`
implementation borrows its receiver. An implementation whose `enter` takes the
receiver by value (a bare `self` or `var self`) moves the caller binding, so a
later read of that argument reports `E4001 UseAfterMove`. Write
`fn enter(self: view Self): dyn Guard` (or `self: lend Self`) when the body
needs to keep using the resource, as in the `render: @scoped(renderer, log)`
example above.

The scope-marker form keeps its existing position restriction. It is valid
only as a direct statement of a `fn` or `state` body, or as a pipeline stage.
The plain named-block form keeps the same position restriction. A deferred
declaration can appear in any lexical scope, but it can only be used after its
declaration and while that scope remains active.

```zith
value
    |> step1: { it + 1 }
    |> render: @scoped(r) { it * 2 };
```

Immediate named-block names keep the existing uniqueness rule per `fn`/`state`
body, including collisions with loop labels. Their names are preserved in the
HIR for tooling and diagnostics but are not part of the ABI or the ZIRL format.

The existing dedicated diagnostics cover scope-marker rejections: a named
block in an invalid position, a marker argument that is not a place or does
not implement `Scope`, and a duplicate immediate name. Any other diagnostic
raised while a named block is checked is prefixed with `in block 'name':`, so
an error deep in a phase points at the phase without the reader having to
reconstruct which block it belongs to.

---

*[Zith Language Specification](Zith-spec.md) — Draft v0.9*
