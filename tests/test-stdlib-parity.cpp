// Shared stdlib parity harness (VM v2 issue #72).
//
// The same stdlib-dependent programs run through the native `zithc` path and
// through the VM v2 path, and the observable behavior (stdout plus exit code)
// is compared. A program that the VM lowers to the unsupported playground
// status (5) while the native path succeeds is a documented divergence and is
// allowed only when the case carries an explicit reason in the table below.
// Any other divergence, including one that runs to completion with different
// output, fails the suite.
#include "test-common.hpp"

#if defined(ZITH_HAS_VM) && defined(ZITHC_BINARY) && defined(ZITH_ENABLE_C_INTEROP)

#include "cli/options.hpp"
#include "session/compilation-session.hpp"
#include "vm/hir-to-vm.hpp"
#include "vm/vm-v2.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace zith;

namespace {

namespace fs = std::filesystem;

// The playground ABI statuses mirror `src/wasm/playground.cpp`. The harness
// runs the VM directly, so it maps `vm::RunStatus` onto that scale to keep the
// "status 5" language in the issue meaningful.
constexpr int kStatusOk               = 0;
constexpr int kStatusTrap             = 3;
constexpr int kStatusOom              = 4;
constexpr int kStatusUnsupported      = 5;
constexpr int kStatusCancelled        = 6;
constexpr int kStatusSandboxViolation = 7;

struct ParityCase {
    const char *name;
    const char *source;
    // Set only for excluded cases where status 5 is an accepted divergence.
    // The observed VM phase and detail are reported separately.
    const char *allowStatus5Reason;
};

constexpr ParityCase kCases[] = {
    {"optional_none_is_null",
     "fn main(): i32 {\n"
     "    let value: ?i32 = null;\n"
     "    if (value is null) { return 17; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"optional_some_presence_and_must",
     "fn main(): i32 {\n"
     "    let value: ?i32 = 41;\n"
     "    if (value) { return must value; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"optional_pointer_niche",
     "fn main(): i32 {\n"
     "    var target: i32 = 23;\n"
     "    let absent: ?*i32 = null;\n"
     "    if (absent is null) {\n"
     "        let present: ?*i32 = &target;\n"
     "        return *must present;\n"
     "    }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"implicit_numeric_enum",
     "enum Legacy { Base = -4, Next }\n"
     "fn main(): i32 {\n"
     "    let value: Legacy = Legacy.Next;\n"
     "    if (value as i32 == -3) { return 19; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"explicit_integer_enum",
     "enum ByteFlag: u8 { Off = 2, On = 255 }\n"
     "fn main(): i32 {\n"
     "    let value: ByteFlag = ByteFlag.On;\n"
     "    if (value as i32 == 255) { return 29; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"tagged_union_checks_and_narrowed_casts",
     "union Value { i32, bool }\n"
     "fn main(): i32 {\n"
     "    let number: Value = Value { 42 };\n"
     "    if (number is bool) { return 1; }\n"
     "    if (number is i32) {\n"
     "        let n: i32 = number;\n"
     "        let flag: Value = Value { true };\n"
     "        if (flag is bool) {\n"
     "            let yes: bool = flag;\n"
     "            if (yes) { return n; }\n"
     "        }\n"
     "    }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"raw_union_cast_in_raw_context",
     "raw union Bits { i32, i64 }\n"
     "fn main(): i32 {\n"
     "    let bits: Bits = Bits { 42 };\n"
     "    let value: i64 = raw bits as i64;\n"
     "    return value as i32;\n"
     "}\n",
     nullptr},
    {"dyn_method_dispatch",
     "interface Biased {\n"
     "    fn value(self, bias: i32): i32\n"
     "}\n"
     "struct First {\n"
     "    base: i32,\n"
     "    fn value(self, bias: i32): i32 { self.base + bias }\n"
     "}\n"
     "struct Second {\n"
     "    base: i32,\n"
     "    fn value(self, bias: i32): i32 { self.base * bias }\n"
     "}\n"
     "fn apply(value: dyn Biased, bias: i32): i32 {\n"
     "    return value.value(bias);\n"
     "}\n"
     "fn main(): i32 {\n"
     "    return apply(First { base: 10 }, 3) + apply(Second { base: 20 }, 3);\n"
     "}\n",
     nullptr},
    {"opaque_checked_extraction",
     "fn main(): i32 {\n"
     "    let value: i32 = 41;\n"
     "    let erased: opaque = value as opaque;\n"
     "    if not (erased is i32) { return 1; }\n"
     "    if (erased is bool) { return 2; }\n"
     "    let matching: ?i32 = erased as i32;\n"
     "    if not (matching is null) {\n"
     "        let payload: i32 = matching;\n"
     "        if (payload != 41) { return 4; }\n"
     "    } else {\n"
     "        return 3;\n"
     "    }\n"
     "    let mismatching: ?bool = erased as bool;\n"
     "    if not (mismatching is null) { return 5; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"runtime_pipe_source_once",
     "struct Counter {\n"
     "    value: i32,\n"
     "    fn next(self: lend Counter): i32 {\n"
     "        self->value = self->value + 1;\n"
     "        self->value\n"
     "    }\n"
     "}\n"
     "fn addOne(value: i32): i32 { value + 1 }\n"
     "fn main(): i32 {\n"
     "    var counter = Counter { value: 0 };\n"
     "    let result = counter.next() |> addOne(it);\n"
     "    if (result == 2 and counter.value == 1) { return 0; }\n"
     "    return 1;\n"
     "}\n",
     nullptr},
    {"runtime_do_keeps_chain_value",
     "fn main(): i32 {\n"
     "    var observed: i32 = 0;\n"
     "    let result = 41 also { observed = it; };\n"
     "    if (observed == 41 and result == 41) { return 0; }\n"
     "    return 1;\n"
     "}\n",
     nullptr},
    {"runtime_state_transition",
     "state Done(value: i32): i32 {\n"
     "    return value;\n"
     "}\n"
     "state Start(value: i32): i32 {\n"
     "    jump Done(value + 42);\n"
     "}\n"
     "fn main(): i32 {\n"
     "    return dock Start(0);\n"
     "}\n",
     nullptr},
    {"aggregate_equality_compares_contents",
     "struct P { x: i32, y: i32 }\n"
     "fn main(): i32 {\n"
     "    var a: P = P { x: 5, y: 6 };\n"
     "    var b: P = P { x: 5, y: 6 };\n"
     "    if (a != b) { return 1; }\n"
     "    var c: P = P { x: 5, y: 7 };\n"
     "    if (a == c) { return 2; }\n"
     "    var xs: [3]i32 = [1, 2, 3];\n"
     "    var ys: [3]i32 = [1, 2, 3];\n"
     "    if (xs != ys) { return 3; }\n"
     "    var some: ?i32 = 5;\n"
     "    var other: ?i32 = 5;\n"
     "    if (some != other) { return 4; }\n"
     "    var absent: ?i32 = null;\n"
     "    if (some == absent) { return 5; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // A slice compares its whole `{ptr, len}` descriptor. Two slices over the
    // same buffer with different lengths are unequal, and two slices with equal
    // data and length are equal even when they are separate descriptors.
    {"slice_equality_compares_length",
     "fn main(): i32 {\n"
     "    var a: [4]i32 = [1, 2, 3, 4];\n"
     "    let short = raw a[0..2];\n"
     "    let full = raw a[0..4];\n"
     "    if (short == full) { return 1; }\n"
     "    if (short != full) { } else { return 2; }\n"
     "    let same1 = raw a[1..3];\n"
     "    let same2 = raw a[1..3];\n"
     "    if (same1 != same2) { return 3; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // A slice stored in a struct field keeps both halves of its `{ptr, len}`
    // descriptor through the literal store and the field read.
    {"slice_struct_field_roundtrip",
     "struct Wrap { data: []i32, extra: i32 }\n"
     "fn main(): i32 {\n"
     "    var a: [4]i32 = [1, 2, 3, 4];\n"
     "    var w: Wrap = Wrap { data: raw a[0..2], extra: 9 };\n"
     "    if (@lengthOf(w.data) != 2) { return 1; }\n"
     "    if (w.data == raw a[0..2]) { } else { return 2; }\n"
     "    if (w.data == raw a[0..4]) { return 3; }\n"
     "    return raw w.data[1];\n"
     "}\n",
     nullptr},
    // A `?[]T` payload keeps both halves of its `{ptr, len}` descriptor through
    // the `Some` wrap and the `must` unwrap.
    {"optional_slice_payload_roundtrip",
     "fn main(): i32 {\n"
     "    var a: [4]i32 = [1, 2, 3, 4];\n"
     "    let s: ?[]i32 = raw a[1..3];\n"
     "    if (s is null) { return 1; }\n"
     "    let inner = must s;\n"
     "    if (@lengthOf(inner) != 2) { return 2; }\n"
     "    return raw inner[0];\n"
     "}\n",
     nullptr},
    {"optional_array_payload_roundtrip",
     "fn main(): i32 {\n"
     "    var c: ?[2]i32 = [1, 2]\n"
     "    if (c is null) { return 1; }\n"
     "    let arr = must c;\n"
     "    if (arr != [1, 2]) { return 2; }\n"
     "    return raw arr[0] + raw arr[1];\n"
     "}\n",
     nullptr},
    // Excluded console/allocator cases remain diagnostic, not parity promises.
    {"console_println_literal",
     "from std/io/console\n"
     "from soon/memory\n"
     "\n"
     "fn main(): i32 {\n"
     "    let heap = HeapAllocator {};\n"
     "    _ = println(heap, \"hello parity\");\n"
     "    return 0;\n"
     "}\n",
     "scope: console output through a dyn Allocator (ADR-0042 excludes allocator "
     "contracts). Passes on both paths; kept as a scope note"},
    {"console_print_no_newline",
     "from std/io/console\n"
     "from soon/memory\n"
     "\n"
     "fn main(): i32 {\n"
     "    let heap = HeapAllocator {};\n"
     "    print(heap, \"a\");\n"
     "    print(heap, \"b\");\n"
     "    return 0;\n"
     "}\n",
     "scope: console output through a dyn Allocator (ADR-0042 excludes allocator "
     "contracts). Passes on both paths; kept as a scope note"},
    {"console_println_two_literals",
     "from std/io/console\n"
     "from soon/memory\n"
     "\n"
     "fn main(): i32 {\n"
     "    let heap = HeapAllocator {};\n"
     "    _ = println(heap, \"a\", \"b\");\n"
     "    return 0;\n"
     "}\n",
     "scope: console output through a dyn Allocator (ADR-0042 excludes allocator "
     "contracts). Passes on both paths; kept as a scope note"},
    {"console_println_format_int",
     "from std/io/console\n"
     "from soon/memory\n"
     "\n"
     "fn main(): i32 {\n"
     "    let heap = HeapAllocator {};\n"
     "    _ = println(heap, \"bucket=#\", 73);\n"
     "    return 0;\n"
     "}\n",
     "excluded: VM lowering rejects variadic print formatting (not in the v2 "
     "lowering subset); ADR-0042 excludes allocator contracts"},

    // These stdlib cases are excluded from acceptance and remain diagnostic.
    {"hash_map_u64_put_get",
     "import soon/collections/hash_map_u64 as hm\n"
     "from soon/memory\n"
     "\n"
     "fn main(): i32 {\n"
     "    let heap = HeapAllocator {};\n"
     "    var map = hm.create(heap);\n"
     "    if not(hm.HashMap.reserve(lend map, 4u64)) {\n"
     "        return 1;\n"
     "    }\n"
     "    if not(hm.HashMap.put(lend map, 1u64, 42u64)) {\n"
     "        return 2;\n"
     "    }\n"
     "    if not(hm.HashMap.contains(view map, 1u64)) {\n"
     "        return 3;\n"
     "    }\n"
     "    let value = hm.HashMap.get(view map, 1u64);\n"
     "    if (value is null or raw value != 42u64) {\n"
     "        return 5;\n"
     "    }\n"
     "    hm.HashMap.destroy(lend map);\n"
     "    return 0;\n"
     "}\n",
     "excluded: VM lowering rejects the external call 'memset' (not in the v2 "
     "validated extern list); ADR-0042 excludes allocator contracts"},
    {"allocator_heap_dyn_dispatch",
     "from soon/memory\n"
     "\n"
     "fn main(): i32 {\n"
     "    let h = HeapAllocator {};\n"
     "    let mem = allocate(h, 64u64, 1u64);\n"
     "    if (mem is null) {\n"
     "        return 1;\n"
     "    }\n"
     "    deallocate(h, mem, 64u64, 1u64);\n"
     "    return 42;\n"
     "}\n",
     "scope: dyn Allocator behavior (ADR-0042 excludes allocator contracts). "
     "Passes on both paths; kept as a scope note"},
    {"inplace_opaque_contract",
     "from soon/memory\n"
     "\n"
     "struct Box {\n"
     "    value: i64,\n"
     "}\n"
     "\n"
     "implement Box as InPlace {\n"
     "    fn inplace(var self, args: opaque): bool {\n"
     "        return true;\n"
     "    }\n"
     "    fn clean(var self) {}\n"
     "}\n"
     "\n"
     "fn main(): i32 {\n"
     "    var box = Box { value: 42 };\n"
     "    if not box.inplace(0) {\n"
     "        return 1;\n"
     "    }\n"
     "    return 42;\n"
     "}\n",
     "scope: allocator and InPlace contracts (ADR-0042 excludes them). Passes on "
     "both paths; kept as a scope note"},
    // The VM register model is 64-bit, so 128-bit integers have no
    // representation and are rejected with status 5 instead of silently
    // wrapping. Native computes the full-width result, so this is a documented
    // unsupported-lowering divergence, not a parity promise.
    {"wide_integer_rejected",
     "fn main(): i32 {\n"
     "    let a: u128 = 9223372036854775807;\n"
     "    let c: u128 = a * 4;\n"
     "    let d: u128 = c / 4;\n"
     "    if (d == a) { return 1; }\n"
     "    return 0;\n"
     "}\n",
     "excluded: 128-bit integers have no 64-bit VM register; VM lowering rejects "
     "them with status 5 instead of wrapping (native computes the full width)"},
    {"wide_integer_layout_query_rejected",
     "fn main(): i32 {\n"
     "    let n: u64 = @sizeOf(u128);\n"
     "    return n as i32;\n"
     "}\n",
     "excluded: @sizeOf(u128) is a layout query whose result type is u64, but the "
     "queried 128-bit type has no VM slot; VM lowering rejects it with status 5 "
     "(native reports 16, the VM layout model would report 8)"},
    {"state_tail_transfer_aggregate_argument_rejected",
     "struct Big { a: i64, b: i64 }\n"
     "state S(n: i32, b: Big): i32 {\n"
     "    if (n == 0) { return b.a as i32; }\n"
     "    jump S(n - 1, b);\n"
     "}\n"
     "fn main(): i32 {\n"
     "    var b: Big = Big { a: 10, b: 32 };\n"
     "    return dock S(1, b);\n"
     "}\n",
     "excluded: a state `jump` tail transfer with a by-value aggregate/array "
     "argument passes a pointer into the outgoing frame, whose arena is reset "
     "before the target runs; VM lowering rejects it with status 5 (native "
     "copies the aggregate and returns 10)"},
    {"slice_return_by_value",
     "fn head(a: *char, n: u64): []char {\n"
     "    raw a[0u64..n]\n"
     "}\n"
     "\n"
     "fn main(): i32 {\n"
     "    var s = head(\"hello\", 3u64);\n"
     "    if (@lengthOf(s) != 3u64) {\n"
     "        return 1;\n"
     "    }\n"
     "    if (raw s[0u64] != 'h') {\n"
     "        return 2;\n"
     "    }\n"
     "    if (raw s[2u64] != 'l') {\n"
     "        return 3;\n"
     "    }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"pointer_dynamic_index",
     "fn nth(a: *char, i: u64): char {\n"
     "    a[i]\n"
     "}\n"
     "\n"
     "fn main(): i32 {\n"
     "    var buf: [3]char = ['a', 'b', 'c'];\n"
     "    var p: *char = @ptrOf(buf);\n"
     "    if nth(p, 0u64) != 'a' {\n"
     "        return 1;\n"
     "    }\n"
     "    if nth(p, 2u64) != 'c' {\n"
     "        return 2;\n"
     "    }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // `soon/string`'s iterator returns a tagged union (`stringCharStep`) whose
    // `End` payload is tested with a qualified `is` from the importing module.
    // This guards the cross-module tagged-union member check on both backends.
    {"soon_string_iterator_end_member",
     "import soon/string as s\n"
     "from soon/memory\n"
     "\n"
     "fn main(): i32 {\n"
     "    let heap = HeapAllocator {};\n"
     "    let a = s.string.init(heap, \"abc\");\n"
     "    var str = raw a;\n"
     "    var iter = str.iter();\n"
     "    var seen: i32 = 0;\n"
     "    for (var i = 0), (i < 10), (i = i + 1) {\n"
     "        var step = iter.next();\n"
     "        if (step is s.End) { break; }\n"
     "        seen = seen + 1;\n"
     "    }\n"
     "    str.destroy();\n"
     "    return seen;\n"
     "}\n",
     nullptr},
    // An optional aggregate (`?S`) proven present by an early-return
    // `if (x is null) { return ...; }` is read as its payload. Native and VM
    // must agree on the extracted field value.
    {"optional_aggregate_early_return_field",
     "struct Pair { first: i32, second: i32 }\n"
     "\n"
     "fn sum(x: ?Pair): i32 {\n"
     "    if (x is null) { return 0; }\n"
     "    return x.first + x.second;\n"
     "}\n"
     "\n"
     "fn main(): i32 {\n"
     "    let p = Pair { first: 4, second: 5 };\n"
     "    let o: ?Pair = p;\n"
     "    return sum(o);\n"
     "}\n",
     nullptr},
    // A `null` member in an annotated pack literal is retyped from the pack's
    // declared member type, then erased into `opaque` and read back. Native and
    // VM must agree on the surviving `len` member.
    {"null_pack_member_roundtrip",
     "fn readAnnotated(x: opaque): u64 {\n"
     "    let p = x as |bytes: ?*u8, len: u64|;\n"
     "    if (p is null) { return 0u64; }\n"
     "    return p.len;\n"
     "}\n"
     "\n"
     "fn main(): i32 {\n"
     "    let a: |bytes: ?*u8, len: u64| = |null, 7u64|;\n"
     "    if (readAnnotated(a) != 7u64) { return 1; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // A `char` or `enum` receiver is a narrow by-value scalar, so the vtable
    // slot passes a data pointer and the concrete method needs an adapter that
    // loads the value back. Without the adapter the method read the pointer's
    // low byte (`'A'` = 65 became 32). Native and VM must agree.
    {"dyn_char_receiver_value",
     "trait Ch { fn code(self): i32; }\n"
     "implement char as Ch { fn code(self: char): i32 { return self as i32; } }\n"
     "fn main(): i32 {\n"
     "    var c: char = 'A';\n"
     "    var a: dyn Ch = c;\n"
     "    if (a.code() != 65) { return 1; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    {"dyn_enum_receiver_value",
     "trait Tag { fn code(self): i32; }\n"
     "enum Color: i8 { Red = 3, Green = 42 }\n"
     "implement Color as Tag { fn code(self: Color): i32 { return self as i32; } }\n"
     "fn main(): i32 {\n"
    "    var c: Color = Color.Green;\n"
    "    var a: dyn Tag = c;\n"
    "    if (a.code() != 42) { return 1; }\n"
    "    return 0;\n"
    "}\n",
    nullptr},
    // `?dyn Trait` is a niche: the representation is the two-word fat pointer
    // itself and `null` is a null data pointer, exactly like native. The VM
    // used to build a tagged `{payload, tag}` layout (17 bytes), so the
    // HIR-synthesised `is null` (`Eq(value, MakeNone)`) compared two distinct
    // block addresses and reported a present value as absent.
    {"optional_dyn_niche_present_and_absent",
     "trait Counter { fn get(self): i32; }\n"
     "struct Cell { v: i32 }\n"
     "implement Cell as Counter { fn get(self): i32 { return self.v; } }\n"
     "fn read(c: ?dyn Counter): i32 {\n"
     "    if (c is null) { return 7; }\n"
     "    return c.get();\n"
     "}\n"
     "fn main(): i32 {\n"
     "    var none: ?dyn Counter = null;\n"
     "    if (read(none) != 7) { return 1; }\n"
     "    if not (none is null) { return 2; }\n"
     "    var c: Cell = Cell { v: 5 };\n"
     "    var d: ?dyn Counter = c;\n"
     "    if (d is null) { return 3; }\n"
     "    if (read(d) != 5) { return 4; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // `@sizeOf(?dyn Trait)` equals `@sizeOf(dyn Trait)` (16 bytes), the
    // documented niche layout, and a concrete value round-trips through a
    // `?dyn` binding and a struct field.
    {"optional_dyn_niche_sizeof_and_roundtrip",
     "trait Counter { fn get(self): i32; }\n"
     "struct Cell { v: i32 }\n"
     "implement Cell as Counter { fn get(self): i32 { return self.v; } }\n"
     "struct Holder { c: ?dyn Counter }\n"
     "fn read(c: ?dyn Counter): i32 {\n"
     "    if (c is null) { return 7; }\n"
     "    return c.get();\n"
     "}\n"
     "fn main(): i32 {\n"
     "    if (@sizeOf(?dyn Counter) != @sizeOf(dyn Counter)) { return 1; }\n"
     "    if (@sizeOf(?dyn Counter) != 16u64) { return 2; }\n"
     "    var c: Cell = Cell { v: 3 };\n"
     "    var h: Holder = Holder { c: c };\n"
     "    if (read(h.c) != 3) { return 3; }\n"
     "    var none: ?dyn Counter = null;\n"
     "    var h2: Holder = Holder { c: none };\n"
     "    if (read(h2.c) != 7) { return 4; }\n"
     "    var s: ?dyn Counter = c;\n"
     "    var t: ?dyn Counter = s;\n"
     "    if (read(t) != 3) { return 5; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // Two `dyn` values built from the same object must compare equal. Native
    // shares one vtable global, so the fat pointer's vtable word is a stable
    // identity; the VM used to materialize a fresh vtable copy per `MakeDyn`,
    // so `a == b` compared two distinct addresses and returned false. The VM
    // now shares one module-level vtable block per (trait, impl).
    {"dyn_vtable_identity_equality",
     "trait Counter { fn get(self): i32; }\n"
     "struct Cell { v: i32 }\n"
     "implement Cell as Counter { fn get(self): i32 { return self.v; } }\n"
     "fn main(): i32 {\n"
     "    var c: Cell = Cell { v: 5 };\n"
     "    var a: dyn Counter = c;\n"
     "    var b: dyn Counter = c;\n"
     "    if (a != a) { return 1; }\n"
     "    if (a != b) { return 2; }\n"
     "    var d: dyn Counter = a;\n"
     "    if (a != d) { return 3; }\n"
     "    var none: ?dyn Counter = null;\n"
     "    var none2: ?dyn Counter = null;\n"
     "    if (none != none2) { return 4; }\n"
     "    var some: ?dyn Counter = c;\n"
     "    if (some == none) { return 5; }\n"
     "    var some2: ?dyn Counter = c;\n"
     "    if (some != some2) { return 6; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // An array-returning function returns a value, not a pointer into its own
    // frame: the callee-built array must be copied into caller-owned storage.
    {"array_return_by_value",
     "fn mkarr(x: i32): [3]i32 { return [x, x + 1, x + 2]; }\n"
     "fn main(): i32 {\n"
     "    var a: [3]i32 = mkarr(5);\n"
     "    if (raw a[0] != 5) { return 1; }\n"
     "    if (raw a[1] != 6) { return 2; }\n"
     "    if (raw a[2] != 7) { return 3; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // An array binding copies by value: writing the copy must not be visible
    // through the source, and a later source write must not be visible through
    // the copy.
    {"array_binding_by_value",
     "fn main(): i32 {\n"
     "    var a: [3]i32 = [5, 6, 7];\n"
     "    var b: [3]i32 = a;\n"
     "    raw a[0] = 99;\n"
     "    if (raw b[0] != 5) { return 1; }\n"
     "    var c: [3]i32 = [0, 0, 0];\n"
     "    c = a;\n"
     "    raw a[1] = 42;\n"
     "    if (raw c[1] != 6) { return 2; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // `%g` must render like C's default `%g` (precision 6, trailing zeros
    // trimmed, shortest of fixed/scientific). The VM used `std::to_string`,
    // which always emits six fixed decimals, so `printf("%g", 3.5)` printed
    // `3.500000` while native printed `3.5`.
    {"printf_general_format_matches_libc",
     "extern fn printf(fmt: *char, ...): i32\n"
     "fn main(): i32 {\n"
     "    _ = printf(\"%g\\n\", 3.5);\n"
     "    _ = printf(\"%g\\n\", 0.00001);\n"
     "    _ = printf(\"%g\\n\", 1000000.0);\n"
     "    _ = printf(\"%g\\n\", 123456.789);\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // C extern return values must match libc: `putchar` returns the byte
    // written, `puts` the characters plus newline, and `snprintf` the
    // untruncated length. The VM returned 0 for putchar/puts, trapped on
    // `puts("")`, and returned the truncated length from snprintf.
    {"extern_return_values_match_libc",
     "extern fn putchar(c: i32): i32\n"
     "extern fn puts(msg: *char): i32\n"
     "extern fn printf(fmt: *char, ...): i32\n"
     "extern fn malloc(size: u64): raw opaque\n"
     "extern fn snprintf(buf: *char, n: u64, fmt: *char, ...): i32\n"
     "extern fn free(ptr: raw opaque): void\n"
     "fn main(): i32 {\n"
     "    if (putchar('A' as i32) != 65) { return 1; }\n"
     "    _ = putchar(10);\n"
     "    if (puts(\"hello\") != 6) { return 2; }\n"
     "    if (puts(\"\") != 1) { return 3; }\n"
     "    var buf: *char = malloc(64) as *char;\n"
     "    if (snprintf(buf, 4, \"%d\", 123456) != 6) { return 4; }\n"
     "    if (snprintf(buf, 64, \"\") != 0) { return 5; }\n"
     "    free(buf as raw opaque);\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // strcmp/strncmp/memcmp must return the byte difference of the first
    // differing bytes, not a sign-only -1/1. Native calls libc; the VM used to
    // return the sign, which diverged whenever the magnitude was read.
    {"extern_comparison_magnitudes_match_libc",
     "extern fn strcmp(a: *char, b: *char): i32\n"
     "extern fn strncmp(a: *char, b: *char, n: u64): i32\n"
     "extern fn memcmp(a: *char, b: *char, n: u64): i32\n"
     "fn main(): i32 {\n"
     "    if (strcmp(\"a\", \"c\") != -2) { return 1; }\n"
     "    if (strcmp(\"z\", \"a\") != 25) { return 2; }\n"
     "    if (strcmp(\"abc\", \"abc\") != 0) { return 3; }\n"
     "    if (strcmp(\"ab\", \"abc\") != -99) { return 4; }\n"
     "    if (strncmp(\"a\", \"c\", 2u64) != -2) { return 5; }\n"
     "    if (memcmp(\"z\", \"a\", 2u64) != 25) { return 6; }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // `printf` must render every conversion the way native's libc does. The VM
    // only handled `%u`/`%d`/`%g` and *trapped* on `%c`/`%x`/`%s`/`%o`/`%f`; it
    // also ignored C's `int` promotion, printing a 64-bit `%u` where libc reads
    // the low 32 bits. Both are covered here through the observable output.
    {"printf_conversions_match_libc",
     "extern fn printf(fmt: *char, ...): i32\n"
     "fn main(): i32 {\n"
     "    _ = printf(\"c=%c\\n\", 65);\n"
     "    _ = printf(\"x=%x X=%X o=%o\\n\", 255, 255, 8);\n"
     "    _ = printf(\"s=%s\\n\", \"hi\");\n"
     "    _ = printf(\"f=%.2f g=%g\\n\", 3.5, 3.5);\n"
     "    _ = printf(\"padded=[%5d][%-5d][%05d]\\n\", 42, 42, 42);\n"
     "    var n: i32 = -1i32;\n"
     "    _ = printf(\"i32 u=%u d=%d\\n\", n, n);\n"
     "    var big: u64 = 4294967297u64;\n"
     "    _ = printf(\"u64 u=%u lu=%lu\\n\", big, big);\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // A range guard on an unsigned value at or above 2^63 used to compare
    // signed on both backends (the synthesized `<`/`<=` nodes carried no
    // operand type), so `x in 1u64..hi` answered wrongly. Native and VM must
    // agree with the explicit `>=`/`<=` form.
    {"unsigned_range_guard_above_i64_max",
     "fn main(): i32 {\n"
     "    let x: u64 = 9223372036854775808u64;\n"
     "    let hi: u64 = 9223372036854775908u64;\n"
     "    if (not (x in 1u64..hi)) { return 1; }\n"
     "    when (x) {\n"
     "        (1u64..hi) { },\n"
     "        (_) { return 2; },\n"
     "    }\n"
     "    var n: i32 = 0;\n"
     "    for (i in 9223372036854775808u64..9223372036854775810u64) {\n"
     "        n = n + 1;\n"
     "    }\n"
     "    return n;\n"
     "}\n",
     nullptr},
    // A `(null)` pattern on an optional subject must lower to the absence test
    // on both backends; the bare `null` literal used to lower to a Never-typed
    // node that neither backend could emit (E5001 / unsupported literal).
    {"when_null_pattern_on_optional",
     "fn classify(s: ?i32): i32 {\n"
     "    when (s) {\n"
     "        (null) { return 10; },\n"
     "        (_) { return 20; },\n"
     "    }\n"
     "    return 30;\n"
     "}\n"
     "fn main(): i32 {\n"
     "    if (classify(null) != 10) { return 1; }\n"
     "    if (classify(7) != 20) { return 2; }\n"
     "    var a: [3]i32 = [1, 2, 3];\n"
     "    var p: ?*i32 = @ptrOf(a);\n"
     "    when (p) {\n"
     "        (null) { return 3; },\n"
     "        (_) { },\n"
     "    }\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // An implicit array-to-slice coercion at a call argument used to copy only
    // the pointer half in the VM: the register width was derived from the
    // source (array) type in `argument_types`, not the callee's `[]T`
    // parameter, so the length half was never written and the callee read a
    // zero-length slice. Native and VM must agree on the length and the sum.
    {"array_to_slice_call_argument",
     "extern fn printf(fmt: *char, ...): i32\n"
     "fn sum(a: []i32): i32 {\n"
     "    var t: i32 = 0;\n"
     "    for (x in a) { t = t + x; }\n"
     "    return t;\n"
     "}\n"
     "fn getlen(a: []i32): u64 { return @lengthOf(a); }\n"
     "fn main(): i32 {\n"
     "    var arr: [5]i32 = [10, 20, 30, 40, 50];\n"
     "    _ = printf(\"sum=%d\\n\", sum(arr));\n"
     "    _ = printf(\"len=%llu\\n\", getlen(arr));\n"
     "    var s: []i32 = raw arr[0..5];\n"
     "    _ = printf(\"sum2=%d\\n\", sum(s));\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // Forwarding an array into a variadic slice with `...` (`sum(...values)`)
    // records the source array type in the call's `argument_types` for the
    // slice parameter. The v2 lowering's variadic-plan guard consulted only
    // that array type and rejected a valid plan ("invalid variadic slice plan
    // in v2 lowering") while native ran it. The guard now accepts a slice on
    // either the callee parameter or the argument, and the width loop uses the
    // callee parameter, so both backends agree.
    {"variadic_slice_array_spread",
     "extern fn printf(fmt: *char, ...): i32\n"
     "fn tally(rest: [...]i32): i32 {\n"
     "    var t: i32 = 0;\n"
     "    for (x in rest) { t = t + x; }\n"
     "    return t;\n"
     "}\n"
     "fn tagged(base: i32, rest: [...]i32): i32 {\n"
     "    var t: i32 = base;\n"
     "    for (x in rest) { t = t + x; }\n"
     "    return t;\n"
     "}\n"
     "fn main(): i32 {\n"
     "    var values: [4]i32 = [1, 2, 3, 6];\n"
     "    var s: []i32 = raw values[0..4];\n"
     "    _ = printf(\"a=%d\\n\", tally(...values));\n"
     "    _ = printf(\"b=%d\\n\", tally(1, 2, 3, 6));\n"
     "    _ = printf(\"c=%d\\n\", tally(...s));\n"
     "    _ = printf(\"d=%d\\n\", tagged(100, ...values));\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // An array whose element is itself a slice (`[N][]T`, and `[][]T`) stores
    // each element as a 16-byte `{ptr, len}` pair. The v2 lowering sized a
    // slice element as 0 (`arrayElementSize`/`lvalueAddress` did not know the
    // register-backed slice kind) and the borrowed for-in binding lowered to
    // `Deref(Ref(a[i]))`, whose `Deref` loaded only the pointer half. So
    // `@lengthOf(row)`, an indexed read, and `a[i] = s` either rejected
    // ("unsupported index assignment in v2 lowering") or silently read a stale
    // length. Native and VM must agree on every length and sum here.
    {"array_of_slices_for_in_and_assignment",
     "extern fn printf(fmt: *char, ...): i32\n"
     "fn main(): i32 {\n"
     "    var a: []i32 = [1, 2];\n"
     "    var b: []i32 = [3, 4, 5];\n"
     "    var grid: [2][]i32 = [a, a];\n"
     "    var t: i32 = 0;\n"
     "    for (row in grid) { t = t + (@lengthOf(row) as i32); }\n"
     "    _ = printf(\"t=%d\\n\", t);\n"
     "    grid[1] = b;\n"
     "    var s = raw grid[1];\n"
     "    _ = printf(\"len=%llu\\n\", @lengthOf(s));\n"
     "    var rows: [2][]i32 = [a, b];\n"
     "    var total: i32 = 0;\n"
     "    for (i in 0..<2) {\n"
     "        var r = raw rows[i];\n"
     "        for (x in r) { total = total + x; }\n"
     "    }\n"
     "    _ = printf(\"total=%d\\n\", total);\n"
     "    return 0;\n"
     "}\n",
     nullptr},
    // A `lend` for-in binding mutates the element in place. Assigning the bare
    // binding name used to lower to a store into a never-allocated slot and
    // fail HIR verification (E5001), so both backends rejected the program.
    // The store now goes through the aliased element, and native and VM must
    // agree on the mutated values.
    {"lend_for_in_binding_mutation",
     "extern fn printf(fmt: *char, ...): i32\n"
     "fn main(): i32 {\n"
     "    var arr: [3]i32 = [1, 2, 3];\n"
     "    for (x in lend arr) { x = x + 100; }\n"
     "    for (x in arr) { _ = printf(\"v=%d\\n\", x); }\n"
    "    return 0;\n"
    "}\n",
     nullptr},
    // `also` over a pipeline whose stage is a `for` is a void-valued pipeline,
    // so its source slot has type `void`. Native codegen materialized an alloca
    // of `void` and asked LLVM's DataLayout for its alignment, which loops
    // forever; the compiler hung on valid input (the VM ran it fine). The slot
    // is now left unallocated and the `also` reload is a no-op. Native and VM
    // must agree on the accumulated sum.
    {"also_over_void_for_stage",
     "extern fn printf(fmt: *char, ...): i32\n"
     "fn main(): i32 {\n"
     "    var arr: [3]i32 = [1, 2, 3];\n"
     "    var s: i32 = 0;\n"
     "    _ = arr |> for (x in it) { s = s + x; } also (s);\n"
     "    _ = printf(\"s=%d\\n\", s);\n"
     "    return 0;\n"
     "}\n",
     nullptr},
};

std::string readFile(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

struct Observed {
    enum class VmPhase {
        NotStarted,
        HirLowering,
        VmLowering,
        VmExecution,
    };

    int status    = -1; // playground status: 0 ok, 3 trap, 4 oom, 5 unsupported
    int exitCode  = -1;
    VmPhase phase = VmPhase::NotStarted;
    std::string output;
    std::string detail;
};

const char *vmPhaseName(Observed::VmPhase phase) {
    switch (phase) {
    case Observed::VmPhase::NotStarted:
        return "not-started";
    case Observed::VmPhase::HirLowering:
        return "hir-lowering";
    case Observed::VmPhase::VmLowering:
        return "vm-lowering";
    case Observed::VmPhase::VmExecution:
        return "vm-execution";
    }
    return "unknown";
}

int playgroundStatus(vm::RunStatus status) {
    switch (status) {
    case vm::RunStatus::Ok:
        return kStatusOk;
    case vm::RunStatus::MissingMain:
    case vm::RunStatus::Trap:
        return kStatusTrap;
    case vm::RunStatus::Unsupported:
        return kStatusUnsupported;
    case vm::RunStatus::Oom:
        return kStatusOom;
    case vm::RunStatus::Cancelled:
        return kStatusCancelled;
    case vm::RunStatus::SandboxViolation:
        return kStatusSandboxViolation;
    }
    return kStatusTrap;
}

const char *playgroundStatusName(int status) {
    switch (status) {
    case kStatusOk:
        return "ok";
    case kStatusTrap:
        return "trap";
    case kStatusOom:
        return "oom";
    case kStatusUnsupported:
        return "status-5";
    case kStatusCancelled:
        return "cancelled";
    }
    return "unknown";
}

/// `zithc` writes `target/` and `cache/` next to the source, so each program
/// runs from its own work directory to keep the tree clean.
Observed runNative(const fs::path &workdir, const fs::path &source) {
    std::error_code ec;
    fs::remove_all(workdir / "cache", ec);
    fs::remove_all(workdir / "target", ec);
    fs::remove_all(workdir / ".zith-cache", ec);

    const fs::path stdoutPath = workdir / "native.stdout";
    const fs::path stderrPath = workdir / "native.stderr";
    const std::string command = std::string("cd \"") + workdir.string() + "\" && \"" +
                                ZITHC_BINARY + "\" --include \"" + ZITH_STDLIB_DIR + "\" run \"" +
                                source.string() + "\" > \"" + stdoutPath.string() + "\" 2> \"" +
                                stderrPath.string() + "\"";
    const int status          = std::system(command.c_str());

    Observed observed;
    if (status < 0) {
        observed.detail = "std::system failed to launch zithc";
        return observed;
    }
    if ((status & 0x7F) != 0) {
        observed.status   = -1;
        observed.exitCode = -1;
        observed.detail   = "zithc terminated by signal";
        return observed;
    }
    observed.status   = kStatusOk;
    observed.exitCode = (status >> 8) & 0xFF;
    observed.output   = readFile(stdoutPath);
    return observed;
}

Observed runVm(const fs::path &source) {
    memory::Arena arena;
    Options options(arena);
    options.includeDirs.push(ZITH_STDLIB_DIR);
    options.targetStage = session::Stage::HirLowered;

    session::CompilationSession session(options, source.string());
    session.setBuffered(true);
    Observed observed;
    observed.phase = Observed::VmPhase::HirLowering;
    if (!session.runTo(session::Stage::HirLowered)) {
        observed.status = kStatusUnsupported;
        for (const auto &diag : session.diags().all()) {
            if (diag.severity != diagnostics::Severity::Error)
                continue;
            if (observed.detail.empty()) {
                observed.detail = diag.message;
            } else {
                observed.detail += ": " + diag.message;
            }
        }
        if (observed.detail.empty())
            observed.detail = "HIR lowering failed without a diagnostic";
        return observed;
    }

    memory::Arena vmArena;
    vm::Module module(vmArena);
    observed.phase = Observed::VmPhase::VmLowering;
    const auto lowered =
        vm::lowerModule(session.hirModule(), session.interner(), session.types(), vmArena, module);
    if (!lowered.ok) {
        observed.status = kStatusUnsupported;
        observed.detail = lowered.message;
        if (observed.detail.empty())
            observed.detail = "VM lowering failed without a diagnostic";
        return observed;
    }

    observed.phase = Observed::VmPhase::VmExecution;
    vm::Vm machine;
    const auto result = machine.runMain(module);
    observed.status   = playgroundStatus(result.status);
    observed.exitCode = static_cast<int>(result.exitCode);
    observed.output   = result.output;
    observed.detail   = result.message;
    if (result.status != vm::RunStatus::Ok && observed.detail.empty())
        observed.detail =
            std::string("VM execution failed with status ") + playgroundStatusName(observed.status);
    return observed;
}

bool sameBehavior(const Observed &native, const Observed &vmRun) {
    return native.status == kStatusOk && vmRun.status == kStatusOk &&
           native.exitCode == vmRun.exitCode && native.output == vmRun.output;
}

void test_parity_requires_success_status() {
    Observed native;
    native.status   = kStatusOk;
    native.exitCode = 0;

    Observed vmRun;
    vmRun.exitCode = native.exitCode;
    vmRun.output   = native.output;

    vmRun.status = kStatusTrap;
    CHECK(!sameBehavior(native, vmRun), "a VM trap cannot match native success");
    vmRun.status = kStatusOom;
    CHECK(!sameBehavior(native, vmRun), "VM OOM cannot match native success");
    vmRun.status = kStatusUnsupported;
    CHECK(!sameBehavior(native, vmRun), "VM unsupported cannot match native success");
    CHECK(playgroundStatus(vm::RunStatus::Trap) == kStatusTrap,
          "VM trap keeps its distinct parity status");
    CHECK(playgroundStatus(vm::RunStatus::Oom) == kStatusOom,
          "VM OOM keeps its distinct parity status");
    CHECK(playgroundStatus(vm::RunStatus::Unsupported) == kStatusUnsupported,
          "VM unsupported keeps its distinct parity status");
    CHECK(playgroundStatus(vm::RunStatus::Cancelled) == kStatusCancelled,
          "VM cancellation keeps its distinct status");
}

} // namespace

void test_stdlib_parity() {
    const fs::path root = fs::temp_directory_path() / "zith-stdlib-parity-tests";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);

    for (const ParityCase &testCase : kCases) {
        const fs::path workdir = root / testCase.name;
        fs::create_directories(workdir, ec);
        const fs::path source = workdir / "main.zithm";
        {
            std::ofstream out(source, std::ios::binary | std::ios::trunc);
            out << testCase.source;
        }

        const Observed native   = runNative(workdir, source);
        const Observed vmRun    = runVm(source);
        const std::string label = std::string("parity: ") + testCase.name;

        if (native.status != kStatusOk) {
            const std::string message = label + " native path failed to run: " + native.detail +
                                        " (VM phase=" + vmPhaseName(vmRun.phase) +
                                        ", detail=" + vmRun.detail + ")";
            CHECK(false, message.c_str());
            continue;
        }

        if (sameBehavior(native, vmRun)) {
            CHECK(true, label.c_str());
            continue;
        }

        if (vmRun.status == kStatusUnsupported) {
            if (testCase.allowStatus5Reason != nullptr) {
                std::printf("  ALLOW: %s (status 5: %s; VM phase=%s, detail=%s)\n", testCase.name,
                            testCase.allowStatus5Reason, vmPhaseName(vmRun.phase),
                            vmRun.detail.c_str());
                CHECK(true, label.c_str());
            } else {
                const std::string message = label + " diverges with status 5 during " +
                                            vmPhaseName(vmRun.phase) +
                                            " and has no allow-list reason: " + vmRun.detail;
                CHECK(false, message.c_str());
            }
            continue;
        }

        // A divergence where the VM ran but produced different behavior is
        // never acceptable, even for allow-listed programs.
        std::printf("  native(exit=%d out=<%s>) vm(%s phase=%s exit=%d detail=<%s> out=<%s>)\n",
                    native.exitCode, native.output.c_str(), playgroundStatusName(vmRun.status),
                    vmPhaseName(vmRun.phase), vmRun.exitCode, vmRun.detail.c_str(),
                    vmRun.output.c_str());
        const std::string message = label + " diverges during " + vmPhaseName(vmRun.phase) + ": " +
                                    playgroundStatusName(vmRun.status) + " vs native";
        CHECK(false, message.c_str());
    }
}

int main() {
    std::printf("stdlib_parity tests\n");
    std::printf("=====================\n\n");
    g_test_passed = 0;
    g_test_failed = 0;
    test_parity_requires_success_status();
    test_stdlib_parity();
    std::printf("\nResults: %d passed, %d failed\n", g_test_passed, g_test_failed);
    return g_test_failed > 0 ? 1 : 0;
}

#else

int main() {
    std::printf(
        "test-stdlib-parity skipped: needs the VM v2 slice, a zithc target and C interop\n");
    return 77;
}

#endif
