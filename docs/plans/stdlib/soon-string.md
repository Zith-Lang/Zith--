# `soon/string` Owning Byte String

Status: signed, conformed

`stdlib/soon/string.zithm` ships an owning, heap-backed byte string with
`init`, `get`, `ptr`, `len`, `empty`, `iter`, `at`, `slice`, `equalsCString`,
`startsWith`, `concat`, and `destroy`, plus the `stringIterator.next` step. It
is the first real `soon/` module and the reference example for a full
draw-to-conform cycle.

This plan fixes the string contract: ownership, byte and bounds behavior, and
the signature of every public symbol. It lists one testable promise id per
public symbol and the test home under `tests/soon/`. The promises are signed by
[`ADR-0068`](../../adr/0068-soon-string-contract.md) and conformed: the
`tests/soon/string/` corpus passes 18/18 on native and on VM v2, and the
`test-soon-modules` harness passes 31/31. Promotion to `std/` is not part of
this step; the gate stays in [soon promotion](soon-promotion.md) and is
unchanged.

Size: module, the owning byte-string surface.

## Current Facts

- The module owns a `data: ?*char`, a `length: u64`, and a stored
  `allocator: dyn Allocator`. It is null-terminated and also carries an
  explicit length. Because `init` and `concat` copy with C-string calls, the
  content never holds a NUL byte; `length` is therefore also the `strlen` of
  `data`.
- It imports the raw C surface through `import "string.h"` and uses `strcpy`,
  `strcat`, `strcmp`, `memcmp`, and `strlen`. The supported `c/string` module
  only declares `memcpy`, `memset`, `strlen`, and `strncmp`, so the module does
  not yet route through the `c` surface.
- `get` and `slice` return a raw view over `data`, so the view aliases the
  owner. There is no separate `view string` type.
- `concat` returns `?Self` and checks `u64` overflow before allocating.
- `char` is one byte and alignment one, so every length in this module is a
  byte count, not a character count.
- The struct fields are private, so a `string` value is only produced by
  `init` or `concat`. External code cannot build one that breaks the field
  invariants.

## Decisions

These decisions close the former open questions. Each names its reversal.

1. **Null termination is part of the contract.** `data` is always
   null-terminated: `data[length] == 0`. `length` counts content bytes and
   excludes the terminator. Every allocation is `length + 1` bytes at
   alignment one. Reversal: the module drops the trailing NUL and relies on
   `length` alone.
2. **`ptr()` promises a C string.** `ptr()` returns `data`, which holds
   `length` content bytes followed by one NUL byte. The pointer is null only
   for a value that was never initialized or was destroyed. Reversal: `data`
   stops being null-terminated and `ptr()` can no longer promise a C string.
3. **`get` and `slice` return an aliasing `view []char`.** No copy and no
   separate `view string` type. `get()` is `data[0..length]`; `slice(start,
   end)` is `data[start..end]`. The view borrows the owner, so the owner must
   outlive it and the caller must not free through it. Reversal: read-only
   accessors return an owning copy or a dedicated view type.
4. **Bounds behavior.** `len`, `empty`, `get`, `at`, `slice`, and `iter` are
   byte-exact and length-based.
   `at(index)` returns `null` when `index >= length`. `slice(start, end)` is
   unchecked; the precondition `start <= end <= length` is the caller's
   responsibility. Reversal: `slice` becomes a checked operation that returns
   `?view []char`.
   **No embedded NUL is reachable through the public API.** `init` and
   `concat` are the only producers and both copy C strings that stop at the
   first NUL (decision 5), and the fields are private. `length` therefore
   always equals `strlen(data)`, and no promise or test depends on content
   with an embedded NUL. A future public constructor that copies a counted
   buffer would make an embedded NUL reachable and would need a new drawing.
5. **C-string operations follow NUL-terminated semantics.** `init`, `ptr`,
   `equalsCString`, `startsWith`, and `concat` treat operands as
   NUL-terminated C strings, so a NUL in an operand argument ends the
   copy or comparison: `init` copies `strlen(str)` bytes, `equalsCString` uses
   `strcmp`, `startsWith` uses `strlen`/`memcmp`, and `concat` uses
   `strcpy`/`strcat`. `concat` truncates at the first NUL, consistent with the
   other C-string operations (owner decision, no longer open). Reversal:
   `concat` and the comparisons become length-based through `memcpy`, so bytes
   after a NUL in an operand would be copied or compared.
6. **Ownership.** `string` owns its buffer and retains the `dyn Allocator`
   used to create it. `destroy(self: lend string)` frees the retained
   `length + 1` bytes through that allocator and resets the value to
   `data = null`, `length = 0`; a second `destroy` frees nothing. `view`
   methods neither mutate nor consume the receiver, and `concat` leaves the
   receiver unchanged. Reversal: the module moves to a borrow-checked
   ownership model or takes the allocator out as a separate parameter.
7. **C interop stays on `import "string.h"`.** Routing through `c/string`
   needs `strcpy`, `strcat`, `strcmp`, and `memcmp` added to that surface and
   is a separate change. Reversal: `c/string` gains those declarations and the
   module routes through it.

## Public Surface

These signatures are the frozen surface for the first promise set. `string` is
the owner type; `stringCharStep` and `stringIterator` are its iterator types.

```zith
pub struct string {
    data: ?*char = null,
    length: u64 = 0,
    allocator: dyn Allocator,
}

pub struct End {}

pub union stringCharStep { End, char }

pub struct stringIterator {
    data: *char,
    length: u64,
    index: u64,
}

implement string {
    pub fn init(allocator: dyn Allocator, str: *char): ?Self;
    pub fn get(self: view string): view []char;
    pub fn ptr(self: view string): ?*char;
    pub fn len(self: view string): u64;
    pub fn empty(self: view string): bool;
    pub fn iter(self: view string): stringIterator;
    pub fn at(self: view string, index: u64): ?char;
    pub fn slice(self: view string, start: u64, end: u64): view []char;
    pub fn equalsCString(self: view string, other: *char): bool;
    pub fn startsWith(self: view string, other: *char): bool;
    pub fn concat(self: view string, other: *char): ?Self;
    pub fn destroy(self: lend string);
}

implement stringIterator {
    pub fn next(var self): stringCharStep;
}
```

## Promises

These promise ids are the testable contract for the first set. They are signed
by [`ADR-0068`](../../adr/0068-soon-string-contract.md) and conformed by the
`tests/soon/string/` corpus.

### ABI-STRING-01

```text
id: ABI-STRING-01
contract: soon/string construction
rule: init allocates length(str)+1 bytes at alignment 1 through the given
allocator, copies the bytes and the trailing NUL, retains the allocator, and
returns the owning string; it returns null when the allocation fails and
leaves no allocation behind.
seam: tests/soon/string/construction.zithm::init_owns_and_terminates
layout: none
fields: none
reverse: init stops owning its buffer or stops retaining the allocator.
```

### ABI-STRING-02

```text
id: ABI-STRING-02
contract: soon/string destruction
rule: destroy frees the retained length+1 bytes through the retained allocator
and resets the value to data null and length 0; a second destroy frees nothing
and the freed size matches the allocated size.
seam: tests/soon/string/lifecycle.zithm::destroy_frees_once_and_is_idempotent
layout: none
fields: none
reverse: destroy stops being idempotent or frees a size other than length+1.
```

### ABI-STRING-03

```text
id: ABI-STRING-03
contract: soon/string size accessors
rule: len returns the content byte count excluding the trailing NUL, which is
also strlen(data) because the content never holds an embedded NUL; empty is
true exactly when len is 0.
seam: tests/soon/string/accessors.zithm::len_counts_bytes and
tests/soon/string/accessors.zithm::empty_matches_len
layout: none
fields: none
reverse: len starts disagreeing with the stored length, or a public producer
makes content with an embedded NUL reachable.
```

### ABI-STRING-04

```text
id: ABI-STRING-04
contract: soon/string C-string view
rule: ptr returns the owned buffer, which holds length content bytes followed
by one NUL byte, and is null only for a value that was never initialized or
was destroyed.
seam: tests/soon/string/accessors.zithm::ptr_is_null_terminated
layout: none
fields: none
reverse: data stops being null-terminated and ptr can no longer promise a C
string.
```

### ABI-STRING-05

```text
id: ABI-STRING-05
contract: soon/string aliasing views
rule: get returns a view []char aliasing the owned buffer and spanning exactly
length bytes, and slice returns a view []char aliasing data[start..end]; both
copy nothing, exclude the trailing NUL, and expect start <= end <= length.
seam: tests/soon/string/accessors.zithm::get_aliases_content and
tests/soon/string/accessors.zithm::slice_aliases_range
layout: none
fields: none
reverse: get or slice returns an owning copy instead of an alias.
```

### ABI-STRING-06

```text
id: ABI-STRING-06
contract: soon/string checked element access
rule: at returns the byte at index as ?char and returns null when index is
greater than or equal to length.
seam: tests/soon/string/accessors.zithm::at_bounds
layout: none
fields: none
reverse: at stops returning null out of range and reads past length instead.
```

### ABI-STRING-07

```text
id: ABI-STRING-07
contract: soon/string iteration
rule: iter returns a stringIterator over the owned buffer; next yields each of
the length bytes in order and then the End member of stringCharStep.
seam: tests/soon/string/iterator.zithm::iter_yields_bytes_then_end
layout: none
fields: none
reverse: next stops terminating with the End member or skips a byte.
```

### ABI-STRING-08

```text
id: ABI-STRING-08
contract: soon/string C-string equality
rule: equalsCString reports true exactly when strcmp(data, other) is 0, so the
comparison stops at the first NUL in either operand.
seam: tests/soon/string/compare_concat.zithm::equals_cstring
layout: none
fields: none
reverse: the comparison becomes length-based and reads past a NUL byte in
either operand.
```

### ABI-STRING-09

```text
id: ABI-STRING-09
contract: soon/string prefix test
rule: startsWith reports true when strlen(other) is at most length and the
first strlen(other) bytes match by memcmp, and reports false when the prefix is
longer than the string.
seam: tests/soon/string/compare_concat.zithm::startswith_prefix
layout: none
fields: none
reverse: startsWith stops rejecting a prefix longer than the receiver.
```

### ABI-STRING-10

```text
id: ABI-STRING-10
contract: soon/string concatenation
rule: concat allocates a new string of self.length + strlen(other) content
bytes plus the trailing NUL, copies both operands as C strings (each truncates
at its first NUL, consistent with the other C-string operations), returns the
new owning string, and leaves the receiver unchanged; it returns null on u64
overflow or allocation failure.
seam: tests/soon/string/compare_concat.zithm::concat_new_string
layout: none
fields: none
reverse: concat mutates the receiver or stops reporting failure as null.
```

## Test Layout

The gate needs one contract test per promise id, on native and VM v2. The test
home is fixed: one directory per module directly under `tests/soon/`, so the
module directory is `tests/soon/string/`:

```text
tests/soon/
  ZithProject.toml        # [paths] test_dir = "."
  string/
    construction.zithm    # ABI-STRING-01
    lifecycle.zithm       # ABI-STRING-02
    accessors.zithm       # ABI-STRING-03..06
    iterator.zithm        # ABI-STRING-07
    compare_concat.zithm  # ABI-STRING-08..10
```

- `test_dir = "."` resolves the module directory directly to
  `tests/soon/string/`. This matches the requested `tests/soon/<module>` shape
  and is the chosen convention. The `tests/lang/` shape (`test_dir = "tests"`
  with files under `tests/soon/tests/string/`) gives the same module name but
  adds a `tests/` level the request does not want, so it is not used.
- Each file is a `#[test]` module. `zithc` derives the module name from the
  path under `test_dir`, so `tests/soon/string/accessors.zithm` reports as
  `string::accessors::<name>`.
- `soon/` is not on the default include path, so the harness runs
  `zithc --include stdlib test tests/soon` (native) and the same with
  `--virtual-machine` (VM v2), like `test-lang-corpus`.

The harness is registered as `test-soon-modules`
(`tests/test-soon-modules.cpp`, modelled on `test-lang-corpus`). It stages the
corpus outside the repository and runs both backends. Current result: 18/18
tests pass on native and on VM v2, and the harness passes 31/31.

## Non-goals

- Does not add UTF-8 or text-encoding semantics. The string is bytes.
- Does not add `append`, `find`, `replace`, or formatting.
- Does not change the compiler or the `c/string` surface.
- Does not promise a stable struct layout or ABI, because this is a `soon/`
  contract; every promise uses `layout: none`.
- Does not promise the allocator-retention contract as a string-specific rule,
  which stays in [allocator ownership](allocator-ownership.md).
- Does not promote the module, add it to the default include path, or change
  the promotion gate.

## Pendências

- None for the contract: the promises are signed by
  [`ADR-0068`](../../adr/0068-soon-string-contract.md) and conformed (18/18 on
  native and VM v2; harness 31/31). The module stays under `soon/` and is not
  promoted; promotion still needs the [soon promotion](soon-promotion.md) gate.
- `tests/soon/README.md` documents an open, pre-existing compiler defect
  (path-dependent `E2007` on `struct -> dyn Trait`) and references an old clean
  `HEAD`. It is left unchanged while the owner decides the destination of the
  lost commits.
