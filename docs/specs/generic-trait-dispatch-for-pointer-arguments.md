# Zith-- Generic Trait Dispatch for Pointer Arguments

Status: implemented

This spec defines how a trait method called through a generic bound resolves
when a generic type argument is a pointer type. It records the required
compile-time and linked behavior for static trait dispatch.

## Problem Statement

A generic type can declare a trait bound and call a required method through a
field of that generic type. When the generic type is instantiated with a
pointer type that has a concrete trait implementation, the compiler can emit
the implementation but still leave the call referring to the abstract trait
method. Compilation then appears to succeed, but linking fails with an
undefined reference. A valid pointer implementation must work through the
generic bound without requiring callers to avoid pointer type arguments.

## Solution

When a generic instance supplies a concrete type for a bounded parameter, a
method call through that bound must link to the concrete implementation for
that type. This includes calls made through a generic field and concrete
pointer type arguments. The call remains statically dispatched and preserves
the behavior of the concrete implementation.

## User Stories

1. As a generic library author, I want to call a required trait method through
   a bounded type parameter, so that generic code can use the contract it
   declares.
2. As a generic library author, I want a method call on a field of a bounded
   type parameter to retain its trait-bound meaning, so that wrapping a value
   in a generic struct does not break method resolution.
3. As a library author, I want a pointer type to satisfy a trait through an
   explicit implementation, so that pointer values can be used as ordinary
   concrete generic arguments.
4. As a caller, I want an instantiation with a pointer type to select that
   pointer type's implementation, so that the call does not remain bound to an
   abstract trait declaration.
5. As a caller, I want a valid generic call to compile and link, so that
   compiler-generated references resolve to emitted implementations.
6. As a caller, I want the method body from the concrete implementation to
   execute, so that generic calls preserve the behavior selected by the
   implementation.
7. As a caller, I want pointer arguments to reach their implementation without
   being treated as trait-object values, so that static trait dispatch retains
   the concrete type.
8. As a library author, I want the same generic abstraction to work with
   non-pointer and pointer type arguments, so that adding pointer support does
   not regress existing concrete instantiations.
9. As a library author, I want separate generic instantiations to use their
   corresponding concrete implementations, so that one instantiation cannot
   accidentally dispatch through another type's implementation.
10. As a caller, I want an implementation emitted for a concrete type to be the
    implementation used by a call through a matching generic bound, so that
    emitted code is reachable through the language's normal method syntax.
11. As a caller, I want the compiler to reject a type that does not satisfy the
    declared bound using the existing semantic diagnostic, so that an invalid
    implementation does not surface later as a linker failure.
12. As a maintainer, I want generic-bound dispatch to preserve the origin of a
    bound declared on a generic parameter, so that resolving a field receiver
    does not replace the bound's authoritative source.
13. As a maintainer, I want regression coverage to exercise the final linked
    behavior, so that an unresolved abstract method cannot pass on the
    strength of frontend or intermediate-representation checks alone.
14. As a maintainer, I want the regression to verify the concrete method's
    result, so that the test detects both a missing link target and incorrect
    dispatch.
15. As a library author, I want this behavior to apply to ordinary methods
    called through a trait bound, so that the contract does not depend on a
    special case for `Hashable`.

## Implementation Decisions

- A generic bound authorizes method lookup inside the generic body. The
  declaration-level generic bound source remains authoritative when the call
  is reached through a generic field.
- Once a generic instance has a concrete type argument, calls through that
  bound must resolve to the concrete type's implementation.
- Pointer types are valid concrete type arguments for this resolution when
  they satisfy the bound.
- Dispatch remains static. This contract does not introduce trait objects,
  runtime lookup, or a new dynamic-dispatch path.
- The call target and receiver adaptation must follow the concrete
  implementation's method signature and existing `self` rules. Dispatch must
  not remain ABI-bound to the abstract trait declaration or introduce
  trait-object dispatch.
- The externally visible contract is successful compilation, linking, and
  execution with the concrete implementation's behavior. Internal call-target
  representation and linker symbol spelling are not specified.
- Existing bound checking and diagnostics remain in force. This spec does not
  make a non-conforming type valid.

## Testing Decisions

- Test external behavior rather than inspecting internal HIR nodes or requiring
  a particular mangled symbol.
- Use one codegen integration test containing a minimal generic type with a
  bounded field, a concrete pointer implementation, and a call through that
  field.
- Require the test program to compile, link, run, and return a value that
  proves the concrete implementation executed.
- Keep the test independent of the standard-library `HashMap` implementation
  so that unrelated collection behavior cannot mask the compiler regression.
- Retain coverage for a non-pointer concrete type to guard existing generic
  trait dispatch.
- Use the existing compile-link-run codegen tests and generic `HashMap` tests
  as prior art for integration coverage.

## Out of Scope

- Designing or changing the `Hashable` API or its hashing algorithm.
- Adding automatic trait implementations for pointer types.
- Changing generic-bound syntax, conformance rules, or bound diagnostics.
- Introducing dynamic dispatch or changing trait-object behavior.
- Changing standard-library collection behavior unrelated to the compiler's
  generic method dispatch.

## Further Notes

The motivating linker failure had both a concrete pointer implementation and
an unresolved reference to the abstract trait method. The implementation
existed in the generated object, but a call inside generic collection methods
still targeted the trait declaration. The regression test should reproduce
that distinction through observable runtime behavior rather than asserting
those particular symbol names.
