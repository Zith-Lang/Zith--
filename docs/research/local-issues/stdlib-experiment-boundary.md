# `stdlib/experiment` Boundary

Status: local scope note

The `stdlib/experiment` corpus is a repository-only prototype area. Keep it
separate from the local generics-and-traits issue specs in this directory.
Nothing in that corpus is a stable `std/` contract or a beta blocker solely
because a prototype or test exists.

## Kept Separate

- Prototype modules under `stdlib/experiment/`.
- Behavior fixtures under `tests/experiment/` and their native CTest harness.
- The experimental stdlib Sequenta plan and corpus notes.
- Any future issue whose acceptance criteria specifically change these
  experimental APIs or their test harness.

The stable `std/memory` verification issue tests only the documented
`std/memory` facade. It must not use `soon/memory` or `experiment/` as a
substitute for stable-facade runtime evidence.

This note records a scope boundary only. It does not move, promote, delete, or
change the prototype sources or tests.
