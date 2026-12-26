# Deferred Named Blocks

Status: accepted

Zith-- keeps `name: { ... }` as an immediately executed named block and adds
`'name: { ... }` as a lexically scoped deferred body. Each later `'name`
expression evaluates that body inline once, which supports reusable code
without introducing closure objects, callable values, or escaping captures.
This partially supersedes the named-block control-flow and placement decisions
in [ADR-0064](0064-zith-minusminus-named-blocks-and-scope-marker.md). The
`#[scope]` marker behavior in ADR-0064 remains unchanged.

Beta scope note: the `break name;` exit for plain named blocks is post-beta.
The compiler rejects it with `E2010` until a later release implements it. This
note changes the beta scope only. The control-flow decision above is unchanged.

## Decision

- A plain named block, `name: { ... }`, executes when control reaches it. Its
  name is a control-flow label. `break name;` exits that block. Existing loop
  label syntax, including `break outer;` and `continue outer;`, does not change.
- A deferred named block, `'name: { ... }`, declares its body but does not
  execute it. Each later `'name` expression in the active lexical scope
  evaluates the body once at the use site.
- A deferred body is not a function, closure, or callable value. It cannot be
  represented by a value that can be stored, passed as an argument, or coerced
  to a function pointer. The result of evaluating the body is an ordinary
  value. A deferred body cannot be used outside its lexical scope or refer to
  itself. Direct or indirect cycles between deferred bodies are rejected.
- Name lookup is lexical. The declaration must precede each use. Captures
  refer to the bindings visible at the declaration. Evaluations share captured
  state, while locals declared in the body are fresh for each evaluation.
  Declaring a body does not move or borrow its captures. Ownership and borrow
  checks run for each evaluation.
- The body has one inferred result type. Its final expression supplies the
  result, or `void` when it has no final expression. `break 'name value;`
  exits the current evaluation with a value compatible with that type.
  `break 'name;` is valid only when the body has type `void`.
- `continue 'name` is rejected. Unlabeled `break`, `continue`, `return`, and
  `jump` in the body resolve against the lexical control-flow context at the
  declaration, not the use site. Each evaluation has its own labeled-break
  target and `defer` scope. Deferred cleanup runs on every exit from that
  evaluation.
- A pipeline's `it` is resolved lexically at the declaration. Macro expansion
  that duplicates a reference AST also duplicates its evaluation.
- Deferred named blocks may be declared in any lexical scope. Plain named
  blocks and the `#[scope]` marker form keep their placement rules from
  ADR-0064.

## Consequences

- Repeated block behavior does not require an environment object or a new
  callable ABI. Lowering can emit the body at each use while preserving shared
  references to outer bindings.
- Sema and lowering must model each use as a distinct evaluation for ownership,
  local initialization, `defer`, and control-flow exits.
- The surface form resembles a callable reference but deliberately has no
  function-pointer coercion or escaping lifetime.
