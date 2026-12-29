#pragma once

#include "memory/arena.hpp"
#include "memory/dyn-array.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace zith::vm {

// VIR and VM semantics evolve independently from the persisted HIR schema.
// Bump the semantic version whenever VM execution/lowering semantics change.
// v2 added the `returnsSlice` function flag to the cached VIR layout; v3 added
// the module-level vtable table (`Module::vtableSlots`) so a `dyn` value's
// vtable pointer is a stable shared identity.
inline constexpr uint16_t kVirSchemaVersion = 3;
// v4 lowers aggregate `==`/`!=` structurally instead of comparing the guest
// addresses of the two operands; v5 copies a `?[N]T` payload by value instead
// of storing its base pointer as a scalar; v6 emits a dyn adapter that loads a
// by-value `char`/`enum` receiver from the vtable data pointer instead of
// passing the pointer itself; v7 copies an array-returning function's result
// into a caller-owned slot instead of returning a pointer into the callee
// frame; v8 makes arrays memory-backed slots so a by-value binding copies the
// elements instead of aliasing the source base pointer; v9 compares a slice
// `==`/`!=` over both halves of its `{ptr, len}` descriptor and moves a
// slice-typed struct field as a `{ptr, len}` pair rather than a bare pointer;
// v10 rejects a module that uses a 128-bit integer or float (no 64-bit register
// representation) instead of silently wrapping it, so a cached module from
// earlier versions must re-lower rather than serve the wrapped result;
// v11 extends that rejection to `@sizeOf`/`@alignOf`/`@offsetOf` layout queries
// on a 128-bit type (whose result is `u64` but whose queried type has no VM
// slot), and walks the whole expression graph so nested layout constants are
// seen, so a v10 cache must re-lower too; v12 rejects a state `jump` tail
// transfer that passes a by-value aggregate or array argument, which would read
// the argument out of the outgoing frame after its arena was reset, so a v11
// cache that lowered such a transfer must re-lower; v13 stores a `dyn`/`?dyn`
// value's vtable pointer as the address of a shared module-level vtable block
// (via `LoadVtable`) instead of a fresh copy per `MakeDyn`, so two `dyn` values
// built from the same object compare equal like native, and a v12 cache that
// materialized per-`MakeDyn` vtables must re-lower.
inline constexpr uint32_t kVmSemanticVersion = 13;

/// Typed value categories used by the v2 execution IR.
enum class ValueType : uint8_t {
    I32,
    I64,
    F32,
    F64,
    Ptr,
    Slice,
    FnRef,
    ExternRef,
    Void,
};

/// Instruction opcodes for the typed v2 runtime.
enum class Op : uint8_t {
    LoadConstI32,
    LoadConstI64,
    LoadConstI64FromPool,
    LoadConstF32,
    LoadConstF64,
    LoadString,
    LoadFnRef,
    LoadExternRef,
    Move,
    AllocBytes,
    MallocBytes,
    StoreBytes,
    StoreI8,
    StoreI64,
    LoadBytes,
    LoadI8,
    LoadI64,
    IndexLoad,
    FieldPtr,
    MakeSlice,
    SlicePtr,
    SliceLen,
    MemCopy,
    Add,
    Sub,
    Mul,
    Div,
    Rem,
    BitAnd,
    BitOr,
    BitXor,
    Shl,
    Shr,
    Neg,
    Not,
    BitNot,
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
    CallFn,
    CallRange,
    TailCallRange,
    CallFnRef,
    CallRangeFnRef,
    CallExtern,
    CallExternRange,
    CallExternRef,
    Ret,
    Branch,
    Branch2,
    Jump,
    NullDeref,
    Trap,
    /// Terminating runtime failure. `imm` carries the `R10001+` runtime error
    /// code, so any `HirRuntimePanic` (not just the optional-extraction
    /// `R10003`) lowers to a single op. Appended last so existing op byte
    /// values stay stable; an older reader rejects it and re-lowers.
    Panic,
    /// Numeric `as` conversion between int/char/enum/float values. `imm` is a
    /// packed source descriptor and `d` a packed destination descriptor; each
    /// descriptor is `width_bits | (signed << 8) | (float << 9)`. Appended after
    /// `Panic` so existing op byte values stay stable; an older reader rejects
    /// it and re-lowers.
    NumericCast,
    /// Load the guest address of a module-level vtable into `dst`. `imm` is an
    /// index into `Module::vtableSlots`. A `dyn`/`?dyn` value stores this
    /// stable per-(trait, impl) address, so two `dyn` values built from the
    /// same object compare equal (matching native's shared vtable global),
    /// instead of comparing two per-`MakeDyn` copies. Appended after
    /// `NumericCast` so existing op byte values stay stable; an older reader
    /// rejects it and re-lowers.
    LoadVtable,
    /// Load the address of the shared all-zero fat-pointer block into `dst`.
    /// This is the `?dyn T` None sentinel: native represents absence with a
    /// null data pointer (an all-zero fat pointer), so the VM uses a readable
    /// zero block instead of the `?*T` `-1` pointer sentinel, letting `is null`
    /// and `==` byte-compare the block like native. Appended after `LoadVtable`
    /// so existing op byte values stay stable; an older reader rejects it.
    LoadNullDyn,
};

/// One v2 instruction row. `a/b/c/d/e` hold register or immediate indices
/// exactly as the opcode requires; `imm` holds a table index, jump target,
/// or a second indirect-call argument. For CallRangeFnRef, `d` is the argument
/// count. For IndexLoad, `d` is a fixed length
/// when bit 0 of `e` is clear and a length-register index when it is set; bit 1
/// marks an explicitly raw access that skips the logical length check, and bit
/// 2 returns the element address instead of loading its first 64-bit word.
struct Instr {
    Op op        = Op::Trap;
    uint16_t a   = 0;
    uint16_t b   = 0;
    uint16_t c   = 0;
    uint16_t imm = 0;
    uint16_t d   = 0;
    uint16_t e   = 0;

    /// `0` is a valid guest offset, so allocation failures are distinguished
    /// separately by the readers of `LinearMemory`.

    [[nodiscard]] static auto trap() -> Instr {
        return Instr{};
    }

    [[nodiscard]] static auto simple(Op value, uint16_t dst, uint16_t lhs, uint16_t rhs = 0)
        -> Instr {
        return Instr{value, dst, lhs, rhs, 0};
    }

    [[nodiscard]] static auto withImm(Op value, uint16_t dst, uint16_t tableIndex) -> Instr {
        return Instr{value, dst, 0, 0, tableIndex};
    }

    [[nodiscard]] static auto callRef(Op value, uint16_t dst, uint16_t fnRef, uint16_t arg0,
                                      uint16_t arg1) -> Instr {
        return Instr{value, dst, fnRef, arg0, arg1};
    }

    [[nodiscard]] static auto callRangeRef(Op value, uint16_t dst, uint16_t fnRef,
                                           uint16_t argBase, uint16_t argCount) -> Instr {
        Instr row;
        row.op  = value;
        row.a   = dst;
        row.b   = fnRef;
        row.c   = argBase;
        row.d   = argCount;
        return row;
    }

    [[nodiscard]] static auto callExtern(Op value, uint16_t dst, uint16_t arg0, uint16_t arg1,
                                         uint16_t tableIndex, uint16_t arg2 = 0, uint16_t arg3 = 0)
        -> Instr {
        Instr row;
        row.op  = value;
        row.a   = dst;
        row.b   = arg0;
        row.c   = arg1;
        row.d   = arg2;
        row.e   = arg3;
        row.imm = tableIndex;
        return row;
    }

    [[nodiscard]] static auto callRange(uint16_t dst, uint16_t argBase, uint16_t argCount,
                                        uint16_t fnIndex) -> Instr {
        Instr row;
        row.op  = Op::CallRange;
        row.a   = dst;
        row.b   = argBase;
        row.c   = argCount;
        row.imm = fnIndex;
        return row;
    }

    [[nodiscard]] static auto tailCallRange(uint16_t argBase, uint16_t argCount, uint16_t fnIndex)
        -> Instr {
        Instr row;
        row.op  = Op::TailCallRange;
        row.b   = argBase;
        row.c   = argCount;
        row.imm = fnIndex;
        return row;
    }

    [[nodiscard]] static auto callExternRange(uint16_t dst, uint16_t argBase, uint16_t argCount,
                                              uint16_t externIndex) -> Instr {
        Instr row;
        row.op  = Op::CallExternRange;
        row.a   = dst;
        row.b   = argBase;
        row.c   = argCount;
        row.imm = externIndex;
        return row;
    }
};

/// Executable instructions followed by a reserved, non-executable trap slot.
class InstructionBody {
    memory::DynArray<Instr> storage_;
    std::size_t size_ = 0;

public:
    explicit InstructionBody(memory::Arena &arena) : storage_(arena) {
        storage_.push(Instr::trap());
    }

    void push(const Instr &instruction) {
        storage_[size_] = instruction;
        ++size_;
        storage_.push(Instr::trap());
    }

    void push(Instr &&instruction) {
        push(static_cast<const Instr &>(instruction));
    }

    [[nodiscard]] auto size() const noexcept -> std::size_t {
        return size_;
    }

    [[nodiscard]] auto empty() const noexcept -> bool {
        return size_ == 0;
    }

    void clear() {
        storage_.clear();
        size_ = 0;
        storage_.push(Instr::trap());
    }

    [[nodiscard]] auto hasValidTrailingSlot() const noexcept -> bool {
        return storage_.size() == size_ + 1U && storage_[size_].op == Op::Trap;
    }

    auto operator[](std::size_t index) noexcept -> Instr & {
        return storage_[index];
    }

    auto operator[](std::size_t index) const noexcept -> const Instr & {
        return storage_[index];
    }

    auto begin() noexcept -> Instr * {
        return storage_.begin();
    }

    auto end() noexcept -> Instr * {
        return storage_.begin() + size_;
    }

    auto begin() const noexcept -> const Instr * {
        return storage_.begin();
    }

    auto end() const noexcept -> const Instr * {
        return storage_.begin() + size_;
    }
};

struct Function {
    std::string_view name;
    ValueType returnType = ValueType::Void;
    uint16_t paramCount  = 0;
    uint16_t regCount    = 0;
    /// True when the function returns an aggregate or array by value (an
    /// address-valued result): register 0 is a hidden return-slot pointer and
    /// the return register is unused. Callers read the result out of that slot.
    bool returnsAggregate = false;
    /// True when the function returns a slice by value. The `{ptr, len}` pair
    /// is returned in two consecutive registers, the first of which is the
    /// value `Ret` names and the second its length. Callers read the length
    /// from the register immediately after the return register.
    bool returnsSlice = false;
    memory::DynArray<ValueType> regTypes;
    InstructionBody body;

    explicit Function(memory::Arena &arena) : regTypes(arena), body(arena) {}
};

struct Module {
    memory::DynArray<Function> functions;
    memory::DynArray<std::string_view> strings;
    memory::DynArray<int64_t> i64Constants;
    memory::DynArray<double> f64Constants;
    memory::DynArray<std::string_view> externs;
    /// One entry per distinct HIR vtable (trait + concrete impl), holding the
    /// function indices of its slots. The VM materializes one linear-memory
    /// vtable block per entry, shared by every `dyn` value built from that
    /// vtable, so the vtable pointer is a stable identity like native's vtable
    /// global. `LoadVtable` names an entry by index.
    memory::DynArray<memory::DynArray<uint16_t>> vtableSlots;

    explicit Module(memory::Arena &arena)
        : functions(arena), strings(arena), i64Constants(arena), f64Constants(arena),
          externs(arena), vtableSlots(arena) {}
};

} // namespace zith::vm
