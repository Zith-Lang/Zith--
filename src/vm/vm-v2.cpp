#include "vm/vm-v2.hpp"

#include "common/test-output-buffer.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace zith::vm {
namespace {

constexpr std::size_t allocationFailure = std::numeric_limits<std::size_t>::max();

struct Frame {
    LinearMemory &memory;
    std::size_t mark;

    explicit Frame(LinearMemory &frameMemory)
        : memory(frameMemory), mark(frameMemory.arenaWatermark()) {}

    Frame(const Frame &)                     = delete;
    auto operator=(const Frame &) -> Frame & = delete;

    ~Frame() {
        memory.restoreArena(mark);
    }
};

struct RunState {
    const Module *module = nullptr;
    LinearMemory *memory = nullptr;
    IoCallbacks io;
    std::vector<std::size_t> stringAddresses;
    std::vector<std::size_t> vtableAddresses;
    std::size_t nullDynAddress = 0;
    common::TestOutputBuffer output;
    std::string message;
    std::string_view lastFunction;
    std::size_t lastInstruction   = 0;
    RunStatus status              = RunStatus::Ok;
    const SandboxOptions *sandbox = nullptr;
    std::uint64_t instructions    = 0;
    std::size_t outputBytes       = 0;
    std::chrono::steady_clock::time_point deadline{};
};

struct FunctionReturn {
    bool ok       = false;
    int64_t value = 0;
    bool hasAux   = false;
    int64_t aux   = 0;
};

struct ExternCall {
    int64_t arg0 = 0;
    int64_t arg1 = 0;
    int64_t arg2 = 0;
    int64_t arg3 = 0;
};

struct NativeSimpleContext {
    RunState *state            = nullptr;
    const Function *function   = nullptr;
    std::vector<int64_t> *regs = nullptr;
    std::size_t *pc            = nullptr;
    bool ok                    = true;
    bool returned              = false;
    int64_t returnValue        = 0;
    bool hasAux                = false;
    int64_t aux                = 0;
};

auto runFunction(RunState &state, const Function &fn, std::vector<int64_t> &regs) -> FunctionReturn;
auto dispatchScalarExtern(RunState &state, std::string_view name, const ExternCall &args,
                          int64_t &result) -> bool;
auto executeNativeExternRange(NativeSimpleContext &context, const Instr &instr) -> bool;

std::atomic<NativeDispatchRunner> nativeDispatchRunner{nullptr};

constexpr int32_t nativeDispatchStopBit = 0x100;

auto stopAfterReadingNextOpcode(int32_t nextOpcode) -> int32_t {
    // Native Dispatch has no state above the Op byte range, so this derived
    // opcode ends the trampoline after the required unconditional read.
    return nextOpcode | nativeDispatchStopBit;
}

auto hasSandboxAdapter(const RunState &state, std::string_view name) -> bool {
    if (state.sandbox == nullptr)
        return true;
    for (const auto &adapter : state.sandbox->adapters)
        if (adapter.name == name)
            return true;
    return false;
}

auto findSandboxAdapter(const RunState &state, std::string_view name) -> const ExternAdapter * {
    if (state.sandbox == nullptr)
        return nullptr;
    for (const auto &adapter : state.sandbox->adapters)
        if (adapter.name == name)
            return &adapter;
    return nullptr;
}

void appendOutput(RunState &state, std::string_view bytes) {
    if (state.sandbox != nullptr &&
        (bytes.size() > state.sandbox->maxOutputBytes ||
         state.outputBytes > state.sandbox->maxOutputBytes - bytes.size())) {
        state.status  = RunStatus::SandboxViolation;
        state.message = "R10005: sandbox output limit exceeded";
        return;
    }
    state.outputBytes += bytes.size();
    state.output.append(bytes);
    if (state.io.writeStdout != nullptr)
        state.io.writeStdout(state.io.context, bytes);
}

auto adapterReadGuest(void *context, std::size_t offset, std::span<std::uint8_t> output) -> bool {
    auto &state      = *static_cast<RunState *>(context);
    const auto bytes = state.memory->read(offset, output.size());
    if (bytes.size() != output.size())
        return false;
    std::copy(bytes.begin(), bytes.end(), output.begin());
    return true;
}

auto adapterWriteGuest(void *context, std::size_t offset, std::span<const std::uint8_t> bytes)
    -> bool {
    auto &state = *static_cast<RunState *>(context);
    return state.memory->write(offset, bytes);
}

auto adapterWriteOutput(void *context, std::string_view bytes) -> bool {
    auto &state = *static_cast<RunState *>(context);
    appendOutput(state, bytes);
    return state.status == RunStatus::Ok;
}

auto adapterReadInputByte(void *context) -> int {
    auto &state = *static_cast<RunState *>(context);
    return state.io.readByte == nullptr ? -1 : state.io.readByte(state.io.context);
}

auto makeAdapterAccess(RunState &state) -> SandboxAdapterAccess {
    return {&state, adapterReadGuest, adapterWriteGuest, adapterWriteOutput, adapterReadInputByte};
}

auto statusText(RunStatus status) -> std::string_view {
    switch (status) {
    case RunStatus::Ok:
        return "ok";
    case RunStatus::MissingMain:
        return "missing main";
    case RunStatus::Trap:
        return "trap";
    case RunStatus::Unsupported:
        return "unsupported";
    case RunStatus::Oom:
        return "out of linear memory";
    case RunStatus::Cancelled:
        return "cancelled";
    case RunStatus::SandboxViolation:
        return "sandbox violation";
    }
    return "unknown status";
}

auto getReg(const std::vector<int64_t> &regs, uint16_t index) -> int64_t {
    if (index < regs.size())
        return regs[index];
    return 0;
}

auto isF64Register(const Function &fn, uint16_t index) -> bool {
    return index < fn.regTypes.size() && fn.regTypes[index] == ValueType::F64;
}

auto getF64Register(const std::vector<int64_t> &regs, uint16_t index) -> double {
    const int64_t bits = getReg(regs, index);
    double value       = 0;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

auto f64RegisterBits(double value) -> int64_t {
    int64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

auto setReg(std::vector<int64_t> &regs, uint16_t index, int64_t value) -> bool {
    if (index >= regs.size())
        return false;
    regs[index] = value;
    return true;
}

/// Sign-extend (signed) or zero-extend (unsigned) the low `width` bits of `bits`
/// into an int64, producing the value a narrower integer type would hold.
auto normalizeIntBits(uint64_t bits, unsigned width, bool is_signed) -> int64_t {
    if (width == 0U || width >= 64U)
        return static_cast<int64_t>(bits);
    const auto mask = (uint64_t{1} << width) - 1U;
    const auto low  = bits & mask;
    if (is_signed && (low & (uint64_t{1} << (width - 1U))) != 0U)
        return static_cast<int64_t>(low | ~mask);
    return static_cast<int64_t>(low);
}

/// Wrap an integer arithmetic result to its declared width. Bits 1-2 of the
/// instruction's `e` field hold the width class (0 -> 64-bit, 1 -> 8, 2 -> 16,
/// 3 -> 32) and bit 0 the operand signedness. Without this a narrow add/sub/mul
/// or left shift kept the full int64 result and diverged from native wrapping.
auto wrapArithResult(int64_t result, uint16_t flags) -> int64_t {
    const unsigned cls = (flags >> 1U) & 3U;
    if (cls == 0U)
        return result;
    const unsigned width   = cls == 1U ? 8U : (cls == 2U ? 16U : 32U);
    const bool is_unsigned = (flags & 1U) != 0U;
    return normalizeIntBits(static_cast<uint64_t>(result), width, !is_unsigned);
}

/// Apply the `NumericCast` opcode's packed source/destination descriptors.
/// Integers are normalized to their declared width (so a narrowing `as` masks
/// and re-signs), floats go through `static_cast`, and int<->float uses the
/// signedness bit so `u64 -> f64` and `f64 -> u32` convert rather than
/// reinterpreting the register bits.
auto applyNumericCast(int64_t input, uint16_t from_desc, uint16_t to_desc) -> int64_t {
    const bool from_float     = (from_desc & 0x200U) != 0U;
    const bool to_float       = (to_desc & 0x200U) != 0U;
    const bool from_signed    = (from_desc & 0x100U) != 0U;
    const bool to_signed      = (to_desc & 0x100U) != 0U;
    const unsigned from_width = from_desc & 0xFFU;
    const unsigned to_width   = to_desc & 0xFFU;

    // The v2 register model widens every float to `f64` (`valueTypeOf` maps
    // F32/F64 alike to `ValueType::F64`), so float storage is always the double
    // bit pattern regardless of the declared width.
    if (from_float && to_float)
        return input;
    if (from_float) {
        double value = 0;
        std::memcpy(&value, &input, sizeof(value));
        if (to_signed) {
            const auto converted = static_cast<int64_t>(value);
            return normalizeIntBits(static_cast<uint64_t>(converted), to_width, true);
        }
        const auto converted = static_cast<uint64_t>(value);
        return normalizeIntBits(converted, to_width, false);
    }
    if (to_float) {
        const auto normalized =
            normalizeIntBits(static_cast<uint64_t>(input), from_width, from_signed);
        const double result = from_signed ? static_cast<double>(normalized)
                                          : static_cast<double>(static_cast<uint64_t>(normalized));
        int64_t bits        = 0;
        std::memcpy(&bits, &result, sizeof(bits));
        return bits;
    }
    return normalizeIntBits(static_cast<uint64_t>(input), to_width, to_signed);
}

auto isNativeSimpleOpcode(Op op) -> bool {
    switch (op) {
    case Op::LoadConstI32:
    case Op::LoadConstI64:
    case Op::LoadConstI64FromPool:
    case Op::LoadConstF32:
    case Op::LoadConstF64:
    case Op::Move:
    case Op::AllocBytes:
    case Op::MallocBytes:
    case Op::StoreBytes:
    case Op::StoreI8:
    case Op::StoreI64:
    case Op::LoadBytes:
    case Op::LoadI8:
    case Op::LoadI64:
    case Op::IndexLoad:
    case Op::FieldPtr:
    case Op::MakeSlice:
    case Op::SlicePtr:
    case Op::SliceLen:
    case Op::MemCopy:
    case Op::Add:
    case Op::Sub:
    case Op::Mul:
    case Op::Div:
    case Op::Rem:
    case Op::BitAnd:
    case Op::BitOr:
    case Op::BitXor:
    case Op::Shl:
    case Op::Shr:
    case Op::Neg:
    case Op::Not:
    case Op::BitNot:
    case Op::Eq:
    case Op::Ne:
    case Op::Lt:
    case Op::Le:
    case Op::Gt:
    case Op::Ge:
    case Op::CallFn:
    case Op::CallExtern:
    case Op::CallExternRange:
    case Op::CallExternRef:
    case Op::Ret:
    case Op::Branch:
    case Op::Branch2:
    case Op::Jump:
        return true;
    default:
        return false;
    }
}

auto executeNativeSimple(NativeSimpleContext &context, int32_t expectedOpcode) -> int32_t {
    static_assert(static_cast<int32_t>(Op::LoadConstI32) == 0);
    static_assert(static_cast<int32_t>(Op::LoadConstI64) == 1);
    static_assert(static_cast<int32_t>(Op::LoadConstI64FromPool) == 2);
    static_assert(static_cast<int32_t>(Op::LoadConstF32) == 3);
    static_assert(static_cast<int32_t>(Op::LoadConstF64) == 4);
    static_assert(static_cast<int32_t>(Op::Move) == 8);
    static_assert(static_cast<int32_t>(Op::AllocBytes) == 9);
    static_assert(static_cast<int32_t>(Op::MallocBytes) == 10);
    static_assert(static_cast<int32_t>(Op::MemCopy) == 22);
    static_assert(static_cast<int32_t>(Op::Add) == 23);
    static_assert(static_cast<int32_t>(Op::Sub) == 24);
    static_assert(static_cast<int32_t>(Op::Mul) == 25);
    static_assert(static_cast<int32_t>(Op::Ge) == 41);
    static_assert(static_cast<int32_t>(Op::CallFn) == 42);
    static_assert(static_cast<int32_t>(Op::CallExtern) == 47);
    static_assert(static_cast<int32_t>(Op::CallExternRange) == 48);
    static_assert(static_cast<int32_t>(Op::CallExternRef) == 49);
    static_assert(static_cast<int32_t>(Op::Ret) == 50);
    static_assert(static_cast<int32_t>(Op::Branch) == 51);
    static_assert(static_cast<int32_t>(Op::Branch2) == 52);
    static_assert(static_cast<int32_t>(Op::Jump) == 53);

    auto &state              = *context.state;
    const auto &fn           = *context.function;
    auto &regs               = *context.regs;
    const std::size_t pc     = *context.pc;
    const Instr &instr       = fn.body[pc];
    const Op op              = static_cast<Op>(expectedOpcode);
    const int32_t nextOpcode = static_cast<int32_t>(fn.body[pc + 1U].op);

    state.lastFunction    = fn.name;
    state.lastInstruction = pc;
    if (op == Op::Ret) {
        context.returned    = true;
        context.returnValue = getReg(regs, instr.a);
        context.hasAux      = fn.returnsSlice;
        context.aux = fn.returnsSlice ? getReg(regs, static_cast<uint16_t>(instr.a + 1)) : 0;
        return stopAfterReadingNextOpcode(nextOpcode);
    }
    if (op == Op::Branch || op == Op::Branch2 || op == Op::Jump) {
        if (op == Op::Jump)
            *context.pc = instr.imm;
        else if (op == Op::Branch)
            *context.pc = getReg(regs, instr.b) != 0 ? instr.imm : pc + 1;
        else
            *context.pc = getReg(regs, instr.b) != 0 ? instr.imm : instr.d;
        return static_cast<int32_t>(fn.body[*context.pc].op);
    }
    const uint16_t dst = instr.a;
    const uint16_t lhs = instr.b;
    const uint16_t rhs = instr.c;
    bool ok            = true;
    switch (op) {
    case Op::LoadConstI32:
    case Op::LoadConstI64:
        ok = setReg(regs, dst, instr.imm);
        break;
    case Op::LoadConstI64FromPool:
        ok = instr.imm < state.module->i64Constants.size() &&
             setReg(regs, dst, state.module->i64Constants[instr.imm]);
        break;
    case Op::LoadConstF32:
    case Op::LoadConstF64: {
        if (instr.imm >= state.module->f64Constants.size()) {
            ok = false;
            break;
        }
        int64_t bits = 0;
        std::memcpy(&bits, &state.module->f64Constants[instr.imm], sizeof(bits));
        ok = setReg(regs, dst, bits);
        break;
    }
    case Op::Move:
        ok = setReg(regs, dst, getReg(regs, lhs));
        break;
    case Op::AllocBytes:
    case Op::MallocBytes: {
        const std::size_t count  = static_cast<std::size_t>(getReg(regs, lhs));
        const std::size_t align  = static_cast<std::size_t>(getReg(regs, rhs));
        const std::size_t offset = op == Op::AllocBytes ? state.memory->allocBytes(count, align)
                                                        : state.memory->mallocBytes(count, align);
        ok = offset != allocationFailure && setReg(regs, dst, static_cast<int64_t>(offset));
        break;
    }
    case Op::StoreBytes: {
        if (instr.imm >= state.module->strings.size()) {
            ok = false;
            break;
        }
        const auto text = state.module->strings[instr.imm];
        const std::vector<uint8_t> bytes(text.begin(), text.end());
        const auto offset = static_cast<std::size_t>(getReg(regs, dst));
        ok                = state.memory->write(offset, bytes);
        break;
    }
    case Op::StoreI64: {
        const auto offset = static_cast<std::size_t>(getReg(regs, dst));
        const auto value  = static_cast<uint64_t>(getReg(regs, lhs));
        std::array<uint8_t, sizeof(value)> bytes{};
        for (std::size_t i = 0; i < bytes.size(); ++i)
            bytes[i] = static_cast<uint8_t>(value >> (i * 8U));
        ok = state.memory->write(offset, bytes);
        break;
    }
    case Op::StoreI8: {
        const auto offset = static_cast<std::size_t>(getReg(regs, dst));
        const std::array<uint8_t, 1> bytes{static_cast<uint8_t>(getReg(regs, lhs))};
        ok = state.memory->write(offset, bytes);
        break;
    }
    case Op::LoadBytes: {
        const auto offset = static_cast<std::size_t>(getReg(regs, lhs));
        const auto count  = static_cast<std::size_t>(getReg(regs, rhs));
        const auto bytes  = state.memory->read(offset, count);
        if (bytes.size() != count) {
            ok = false;
            break;
        }
        int64_t value = 0;
        for (std::size_t i = 0; i < count && i < sizeof(value); ++i)
            value = (value << 8) | bytes[i];
        ok = setReg(regs, dst, value);
        break;
    }
    case Op::LoadI64: {
        const auto offset = static_cast<std::size_t>(getReg(regs, lhs));
        const auto bytes  = state.memory->read(offset, sizeof(uint64_t));
        if (bytes.size() != sizeof(uint64_t)) {
            ok = false;
            break;
        }
        uint64_t value = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i)
            value |= static_cast<uint64_t>(bytes[i]) << (i * 8U);
        ok = setReg(regs, dst, static_cast<int64_t>(value));
        break;
    }
    case Op::LoadI8: {
        const auto offset = static_cast<std::size_t>(getReg(regs, lhs));
        const auto bytes  = state.memory->read(offset, 1U);
        ok                = bytes.size() == 1U && setReg(regs, dst, bytes[0]);
        break;
    }
    case Op::IndexLoad: {
        const auto index         = getReg(regs, rhs);
        const bool raw           = (instr.e & 2U) != 0U;
        const bool addressResult = (instr.e & 4U) != 0U;
        if (index < 0) {
            ok = false;
            break;
        }
        if (!raw) {
            const auto signedSize = (instr.e & 1U) != 0U ? getReg(regs, instr.d) : instr.d;
            if (signedSize < 0 ||
                static_cast<uint64_t>(index) >= static_cast<uint64_t>(signedSize)) {
                ok = false;
                break;
            }
        }
        const auto base = getReg(regs, lhs);
        if (base < 0) {
            ok = false;
            break;
        }
        const auto element       = static_cast<uint64_t>(instr.imm);
        const auto unsignedIndex = static_cast<uint64_t>(index);
        const auto baseOffset    = static_cast<uint64_t>(base);
        if (unsignedIndex > std::numeric_limits<uint64_t>::max() / element) {
            ok = false;
            break;
        }
        const auto relative = unsignedIndex * element;
        if (baseOffset > std::numeric_limits<uint64_t>::max() - relative) {
            ok = false;
            break;
        }
        const auto address = baseOffset + relative;
        const auto offset  = static_cast<std::size_t>(address);
        if (static_cast<uint64_t>(offset) != address) {
            ok = false;
            break;
        }
        if (addressResult) {
            ok = setReg(regs, dst, static_cast<int64_t>(address));
            break;
        }
        const auto bytes = state.memory->read(offset, sizeof(uint64_t));
        if (bytes.size() != sizeof(uint64_t)) {
            ok = false;
            break;
        }
        uint64_t value = 0;
        for (std::size_t i = 0; i < bytes.size(); ++i)
            value |= static_cast<uint64_t>(bytes[i]) << (i * 8U);
        ok = setReg(regs, dst, static_cast<int64_t>(value));
        break;
    }
    case Op::FieldPtr: {
        const std::size_t base = static_cast<std::size_t>(getReg(regs, lhs));
        ok                     = setReg(regs, dst, static_cast<int64_t>(base + instr.imm));
        break;
    }
    case Op::MakeSlice:
        ok = setReg(regs, dst, getReg(regs, lhs)) &&
             setReg(regs, static_cast<uint16_t>(dst + 1), getReg(regs, rhs));
        break;
    case Op::SlicePtr:
        ok = lhs + 1 < regs.size() && setReg(regs, dst, regs[lhs]);
        break;
    case Op::SliceLen:
        ok = lhs + 1 < regs.size() && setReg(regs, dst, regs[lhs + 1]);
        break;
    case Op::MemCopy: {
        const auto dstOffset = static_cast<std::size_t>(getReg(regs, dst));
        const auto srcOffset = static_cast<std::size_t>(getReg(regs, lhs));
        const auto count     = static_cast<std::size_t>(getReg(regs, rhs));
        ok                   = state.memory->copy(dstOffset, srcOffset, count);
        break;
    }
    case Op::Add:
    case Op::Sub:
    case Op::Mul:
    case Op::Div:
    case Op::Rem:
    case Op::BitAnd:
    case Op::BitOr:
    case Op::BitXor:
    case Op::Shl:
    case Op::Shr:
        if (isF64Register(fn, lhs) &&
            (op == Op::Add || op == Op::Sub || op == Op::Mul || op == Op::Div || op == Op::Rem)) {
            const double left  = getF64Register(regs, lhs);
            const double right = getF64Register(regs, rhs);
            double result      = 0;
            if (op == Op::Add)
                result = left + right;
            else if (op == Op::Sub)
                result = left - right;
            else if (op == Op::Mul)
                result = left * right;
            else if (op == Op::Div)
                result = left / right;
            else
                result = std::fmod(left, right);
            ok = setReg(regs, dst, f64RegisterBits(result));
        } else {
            const int64_t left  = getReg(regs, lhs);
            const int64_t right = getReg(regs, rhs);
            int64_t result      = 0;
            // Bit 0 of `e` marks an unsigned operand type for the
            // signedness-sensitive ops; the register model is int64, so the
            // operation itself must reinterpret the bits.
            const bool is_unsigned = (instr.e & 1U) != 0U;
            if (op == Op::Div || op == Op::Rem) {
                if (right == 0) {
                    ok = false;
                    break;
                }
                if (is_unsigned) {
                    const auto uleft  = static_cast<uint64_t>(left);
                    const auto uright = static_cast<uint64_t>(right);
                    result = static_cast<int64_t>(op == Op::Div ? uleft / uright
                                                                : uleft % uright);
                } else {
                    result = op == Op::Div ? left / right : left % right;
                }
            } else if (op == Op::Add) {
                result = left + right;
            } else if (op == Op::Sub) {
                result = left - right;
            } else if (op == Op::Mul) {
                result = left * right;
            } else if (op == Op::BitAnd) {
                result = left & right;
            } else if (op == Op::BitOr) {
                result = left | right;
            } else if (op == Op::BitXor) {
                result = left ^ right;
            } else if (op == Op::Shl) {
                result = left << (right & 63);
            } else if (is_unsigned) {
                result = static_cast<int64_t>(static_cast<uint64_t>(left) >> (right & 63));
            } else {
                result = left >> (right & 63);
            }
            ok = setReg(regs, dst, wrapArithResult(result, instr.e));
        }
        break;
    case Op::Neg:
        // A narrow integer negation wraps to its declared width just as the
        // native `CreateNeg` does at the LLVM type width, so `i8` -(-128) is
        // -128 rather than 128. The `e` field carries the same width class and
        // signedness bits the add/sub/mul path uses; a float operand is
        // `ValueType::F64` and its class is 0, so `wrapArithResult` is a no-op.
        ok = setReg(regs, dst,
                    isF64Register(fn, lhs)
                        ? f64RegisterBits(-getF64Register(regs, lhs))
                        : wrapArithResult(-getReg(regs, lhs), instr.e));
        break;
    case Op::Not:
        ok = setReg(regs, dst, getReg(regs, lhs) == 0 ? 1 : 0);
        break;
    case Op::BitNot:
        ok = setReg(regs, dst, wrapArithResult(~getReg(regs, lhs), instr.e));
        break;
    case Op::Eq:
    case Op::Ne:
    case Op::Lt:
    case Op::Le:
    case Op::Gt:
    case Op::Ge: {
        bool result = false;
        if (isF64Register(fn, lhs) && isF64Register(fn, rhs)) {
            const double left  = getF64Register(regs, lhs);
            const double right = getF64Register(regs, rhs);
            switch (op) {
            case Op::Eq:
                result = left <= right && left >= right;
                break;
            case Op::Ne:
                result = !(left <= right && left >= right);
                break;
            case Op::Lt:
                result = left < right;
                break;
            case Op::Le:
                result = left <= right;
                break;
            case Op::Gt:
                result = left > right;
                break;
            case Op::Ge:
                result = left >= right;
                break;
            default:
                break;
            }
        } else {
            const int64_t left  = getReg(regs, lhs);
            const int64_t right = getReg(regs, rhs);
            const bool is_unsigned = (instr.e & 1U) != 0U;
            const auto uleft  = static_cast<uint64_t>(left);
            const auto uright = static_cast<uint64_t>(right);
            switch (op) {
            case Op::Eq:
                result = left == right;
                break;
            case Op::Ne:
                result = left != right;
                break;
            case Op::Lt:
                result = is_unsigned ? uleft < uright : left < right;
                break;
            case Op::Le:
                result = is_unsigned ? uleft <= uright : left <= right;
                break;
            case Op::Gt:
                result = is_unsigned ? uleft > uright : left > right;
                break;
            case Op::Ge:
                result = is_unsigned ? uleft >= uright : left >= right;
                break;
            default:
                break;
            }
        }
        ok = setReg(regs, dst, result ? 1 : 0);
        break;
    }
    case Op::CallFn: {
        const auto *callee = &state.module->functions[instr.imm];
        std::vector<int64_t> calleeRegs(callee->regCount, 0);
        if (callee->paramCount > 0)
            calleeRegs[0] = getReg(regs, lhs);
        if (callee->paramCount > 1)
            calleeRegs[1] = getReg(regs, rhs);
        const auto result = runFunction(state, *callee, calleeRegs);
        ok                = result.ok && setReg(regs, dst, result.value);
        if (ok && result.hasAux)
            ok = setReg(regs, static_cast<uint16_t>(dst + 1), result.aux);
        break;
    }
    case Op::CallExtern: {
        const auto name = state.module->externs[instr.imm];
        const ExternCall args{getReg(regs, lhs), getReg(regs, rhs), getReg(regs, instr.d),
                              getReg(regs, instr.e)};
        int64_t result = 0;
        ok = dispatchScalarExtern(state, name, args, result) && setReg(regs, dst, result);
        break;
    }
    case Op::CallExternRef: {
        const auto ref  = static_cast<std::size_t>(getReg(regs, lhs));
        const auto name = state.module->externs[ref];
        const ExternCall args{getReg(regs, rhs), getReg(regs, instr.imm), getReg(regs, instr.d),
                              getReg(regs, instr.e)};
        int64_t result = 0;
        ok = dispatchScalarExtern(state, name, args, result) && setReg(regs, dst, result);
        break;
    }
    case Op::CallExternRange:
        ok = executeNativeExternRange(context, instr);
        break;
    default:
        ok = false;
        break;
    }
    if (!ok) {
        context.ok = false;
        return stopAfterReadingNextOpcode(nextOpcode);
    }

    *context.pc = pc + 1;
    return nextOpcode;
}

auto findFunction(const Module &module, std::string_view name) -> const Function * {
    for (const auto &fn : module.functions)
        if (fn.name == name)
            return &fn;
    return nullptr;
}

auto missingRegister(const Function &fn, uint16_t index, bool pair) -> bool {
    const uint32_t count = static_cast<uint32_t>(fn.regCount);
    return index >= count || (pair && static_cast<uint32_t>(index) + 1 >= count);
}

auto invalidJumpTarget(const Function &fn, const Instr &instr) -> bool {
    return instr.imm >= fn.body.size();
}

/// Render one conversion with the host `snprintf`. A null buffer with size 0
/// returns the exact byte count, so the result is sized once and filled in
/// place. Returning a fresh string keeps the caller's buffer out of the C call.
template <typename T>
auto renderSnprintf(const std::string &spec, T value) -> std::string {
    const int needed = std::snprintf(nullptr, 0, spec.c_str(), value);
    if (needed <= 0)
        return std::string();
    std::string rendered(static_cast<std::size_t>(needed) + 1U, '\0');
    (void)std::snprintf(rendered.data(), rendered.size(), spec.c_str(), value);
    rendered.resize(static_cast<std::size_t>(needed));
    return rendered;
}

/// Emulate the host C library's `printf` conversions. Native links the real
/// libc, so the VM must render every conversion the same way. Instead of
/// reimplementing flags/width/precision (and getting `%c`, `%x`, `%s` or `%f`
/// wrong, or trapping on them), each conversion is parsed here and the actual
/// rendering is delegated to the host `snprintf`, which is the exact reference.
/// The register model keeps every value in 64 bits, so an integer conversion
/// without a length modifier reads the low 32 bits (the C `int` promotion) and
/// one with `l`/`ll`/`z`/`t`/`j` reads all 64, matching what libc reads from
/// the varargs on x86-64. A `%s` argument is a guest offset, so the bytes are
/// read out of linear memory and passed to the host as a C string.
auto formatVariadic(RunState &state, std::string_view format, std::span<const int64_t> args,
                    std::size_t firstArgument, std::string &output) -> bool {
    std::size_t nextArgument = firstArgument;
    std::size_t i            = 0;
    while (i < format.size()) {
        const char ch = format[i];
        if (ch != '%') {
            output.push_back(ch);
            ++i;
            continue;
        }
        ++i;
        if (i >= format.size())
            return false;
        if (format[i] == '%') {
            output.push_back('%');
            ++i;
            continue;
        }

        std::string spec = "%";
        while (i < format.size() &&
               (format[i] == '-' || format[i] == '+' || format[i] == ' ' ||
                format[i] == '#' || format[i] == '0')) {
            spec.push_back(format[i]);
            ++i;
        }
        if (i < format.size() && format[i] == '*') {
            if (nextArgument >= args.size())
                return false;
            spec += std::to_string(static_cast<int>(args[nextArgument++]));
            ++i;
        } else {
            while (i < format.size() && format[i] >= '0' && format[i] <= '9') {
                spec.push_back(format[i]);
                ++i;
            }
        }
        if (i < format.size() && format[i] == '.') {
            spec.push_back('.');
            ++i;
            if (i < format.size() && format[i] == '*') {
                if (nextArgument >= args.size())
                    return false;
                spec += std::to_string(static_cast<int>(args[nextArgument++]));
                ++i;
            } else {
                while (i < format.size() && format[i] >= '0' && format[i] <= '9') {
                    spec.push_back(format[i]);
                    ++i;
                }
            }
        }
        // Length modifier. Only the width it implies matters here; the
        // conversion is re-emitted with a normalised `ll` for integers.
        unsigned integerBits = 32;
        if (i < format.size() && format[i] == 'h') {
            integerBits = 16;
            ++i;
            if (i < format.size() && format[i] == 'h') {
                integerBits = 8;
                ++i;
            }
        } else if (i < format.size() && format[i] == 'l') {
            integerBits = 64;
            ++i;
            if (i < format.size() && format[i] == 'l')
                ++i;
        } else if (i < format.size() &&
                   (format[i] == 'z' || format[i] == 't' || format[i] == 'j')) {
            integerBits = 64;
            ++i;
        } else if (i < format.size() && format[i] == 'L') {
            ++i; // long double: the VM stores doubles, so render as `double`.
        }
        if (i >= format.size())
            return false;
        const char conversion = format[i];
        ++i;
        if (nextArgument >= args.size())
            return false;
        const std::int64_t rawValue = args[nextArgument++];
        const auto mask = integerBits >= 64 ? ~std::uint64_t{0}
                                            : ((std::uint64_t{1} << integerBits) - 1U);

        switch (conversion) {
        case 'd':
        case 'i': {
            const std::uint64_t masked = static_cast<std::uint64_t>(rawValue) & mask;
            const std::int64_t signedValue =
                integerBits >= 64
                    ? static_cast<std::int64_t>(masked)
                    : (static_cast<std::int64_t>(masked << (64U - integerBits)) >>
                       (64U - integerBits));
            spec += "ll";
            spec.push_back(conversion);
            output += renderSnprintf(spec, static_cast<long long>(signedValue));
            break;
        }
        case 'o':
        case 'u':
        case 'x':
        case 'X': {
            const std::uint64_t masked = static_cast<std::uint64_t>(rawValue) & mask;
            spec += "ll";
            spec.push_back(conversion);
            output += renderSnprintf(spec, static_cast<unsigned long long>(masked));
            break;
        }
        case 'c': {
            spec.push_back('c');
            output += renderSnprintf(spec, static_cast<int>(static_cast<std::int32_t>(rawValue)));
            break;
        }
        case 's': {
            const std::string text(
                state.memory->cstring(static_cast<std::size_t>(rawValue)));
            spec.push_back('s');
            output += renderSnprintf(spec, text.c_str());
            break;
        }
        case 'f':
        case 'F':
        case 'e':
        case 'E':
        case 'g':
        case 'G':
        case 'a':
        case 'A': {
            double floating = 0;
            std::memcpy(&floating, &rawValue, sizeof(floating));
            spec.push_back(conversion);
            output += renderSnprintf(spec, floating);
            break;
        }
        default:
            return false;
        }
    }
    return true;
}

using ExternHandler = auto (*)(RunState &, const ExternCall &, std::int64_t &) -> bool;

auto externPuts(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    const std::string_view text = state.memory->cstring(static_cast<std::size_t>(args.arg0));
    appendOutput(state, text);
    appendOutput(state, "\n");
    // C's `puts` returns a nonnegative number on success (the characters
    // written plus the newline), and it succeeds for an empty string (returns
    // 1). The VM used to return 0 and to trap on an empty string, so a program
    // reading the result or calling `puts("")` diverged from native.
    result = static_cast<std::int64_t>(text.size()) + 1;
    return true;
}

auto externPutchar(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    const char value = static_cast<char>(args.arg0);
    appendOutput(state, std::string_view(&value, 1U));
    // C's `putchar` returns the character written as an `unsigned char`
    // widened to `int`, not 0. The VM returned 0, so `putchar('A')` read back
    // as 0 instead of 65.
    result = static_cast<std::int64_t>(static_cast<unsigned char>(value));
    return true;
}

auto externWriteStdout(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    (void)result;
    if (args.arg1 > 0) {
        const std::string_view text = state.memory->stringView(static_cast<std::size_t>(args.arg0),
                                                               static_cast<std::size_t>(args.arg1));
        appendOutput(state, text);
    }
    return true;
}

auto externMalloc(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    result = static_cast<std::int64_t>(
        state.memory->mallocBytes(static_cast<std::size_t>(args.arg0), 1));
    return true;
}

auto externAlignedAlloc(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    result = 0;
    if (args.arg0 <= 0 || args.arg1 <= 0)
        return true;

    const auto alignment = static_cast<std::uint64_t>(args.arg0);
    const auto size      = static_cast<std::uint64_t>(args.arg1);
    if (!std::in_range<std::size_t>(alignment) || !std::in_range<std::size_t>(size) ||
        (alignment & (alignment - 1U)) != 0U || size % alignment != 0U)
        return true;

    const auto offset = state.memory->mallocBytes(static_cast<std::size_t>(size),
                                                  static_cast<std::size_t>(alignment));
    if (offset == allocationFailure)
        return true;
    if (!std::in_range<std::int64_t>(offset)) {
        (void)state.memory->freeBytes(offset);
        return true;
    }
    result = static_cast<std::int64_t>(offset);
    return true;
}

/// Zero-initializing allocation used by the stdlib hash maps. A zero or
/// overflowing request returns null, matching the C contract instead of
/// trapping on the multiplication.
auto externCalloc(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    const auto count = static_cast<std::uint64_t>(args.arg0);
    const auto size  = static_cast<std::uint64_t>(args.arg1);
    if (count == 0 || size == 0 || count > std::numeric_limits<std::uint64_t>::max() / size) {
        result = 0;
        return true;
    }
    const auto total         = count * size;
    const std::size_t offset = state.memory->mallocBytes(static_cast<std::size_t>(total), 1);
    if (offset == allocationFailure) {
        result = 0;
        return true;
    }
    const std::vector<std::uint8_t> zeros(static_cast<std::size_t>(total), 0);
    if (!state.memory->write(offset, zeros))
        return false;
    result = static_cast<std::int64_t>(offset);
    return true;
}

auto externFree(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    (void)result;
    (void)state.memory->freeBytes(static_cast<std::size_t>(args.arg0));
    return true;
}

auto externRealloc(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    result = static_cast<std::int64_t>(state.memory->reallocBytes(
        static_cast<std::size_t>(args.arg0), static_cast<std::size_t>(args.arg1), 1));
    return true;
}

auto externSnprintf(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    const std::string_view text = state.memory->cstring(static_cast<std::size_t>(args.arg2));
    std::string formatted;
    // The scalar dispatch carries a single variadic value in `arg3`; the range
    // dispatch handles the general case. Render it through the shared emulation
    // so `%c`/`%x`/`%s`/`%f` and the C `int` promotion behave like native.
    const std::array<std::int64_t, 1> variadic{args.arg3};
    if (!formatVariadic(state, text, variadic, 0, formatted))
        return false;
    // C's `snprintf` returns the number of bytes that *would* have been written
    // had the buffer been large enough, not the truncated count, and it writes
    // nothing (but still returns that length) for size 0. The VM returned the
    // truncated length, so `snprintf(buf, 4, "%d", 123456)` returned 3 instead
    // of native's 6.
    const auto fullSize = static_cast<std::int64_t>(formatted.size());
    if (args.arg1 > 0) {
        if (formatted.size() >= static_cast<std::size_t>(args.arg1))
            formatted.resize(static_cast<std::size_t>(args.arg1) - 1U);
        if (!state.memory->writeString(static_cast<std::size_t>(args.arg0), formatted))
            return false;
    }
    result = fullSize;
    return true;
}

auto externStrlen(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    const std::string_view text = state.memory->cstring(static_cast<std::size_t>(args.arg0));
    result                      = static_cast<std::int64_t>(text.size());
    return true;
}

auto externMemcpy(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    if (!state.memory->copy(static_cast<std::size_t>(args.arg0),
                            static_cast<std::size_t>(args.arg1),
                            static_cast<std::size_t>(args.arg2)))
        return false;
    result = args.arg0;
    return true;
}

/// Byte-wise comparison of two buffers over `count` (arg2) bytes, returning a
/// negative, zero, or positive value in `result`. Stops at the first difference
/// and, when `stopAtNul` is set, at a NUL byte within the range (`strncmp`);
/// otherwise it compares the whole range (`memcmp`). Returns false when a read
/// fails.
auto compareBytes(RunState &state, const ExternCall &args, bool stopAtNul, std::int64_t &result)
    -> bool {
    const std::size_t lhsOffset = static_cast<std::size_t>(args.arg0);
    const std::size_t rhsOffset = static_cast<std::size_t>(args.arg1);
    const std::size_t count     = static_cast<std::size_t>(args.arg2);
    for (std::size_t i = 0; i < count; ++i) {
        const auto left  = state.memory->read(lhsOffset + i, 1);
        const auto right = state.memory->read(rhsOffset + i, 1);
        if (left.size() != 1 || right.size() != 1)
            return false;
        const auto lhs = static_cast<unsigned char>(left[0]);
        const auto rhs = static_cast<unsigned char>(right[0]);
        if (lhs != rhs) {
            // C's `strncmp`/`memcmp` return the byte difference
            // `(unsigned char)a - (unsigned char)b`, not a sign-only -1/1, so
            // callers that read the magnitude (common in hand-written C code)
            // must see the same value as native. A sign-only result diverged.
            result = static_cast<std::int64_t>(lhs) - static_cast<std::int64_t>(rhs);
            return true;
        }
        if (stopAtNul && lhs == 0)
            break;
    }
    result = 0;
    return true;
}

/// Byte-wise comparison used by the stdlib input parsers. The comparison stops
/// at the first difference or at a NUL byte within `count` bytes.
auto externStrncmp(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    return compareBytes(state, args, /*stopAtNul=*/true, result);
}

/// Copy the NUL-terminated string at `src` (arg1) into `dst` (arg0), including
/// the terminator. The caller owns `dst`; the handler assumes it has room for
/// the source bytes plus the terminator, matching the C contract.
auto externStrcpy(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    const std::string_view text = state.memory->cstring(static_cast<std::size_t>(args.arg1));
    if (!state.memory->writeString(static_cast<std::size_t>(args.arg0), text))
        return false;
    result = args.arg0;
    return true;
}

/// Append the NUL-terminated string at `src` (arg1) to the string at `dst`
/// (arg0). The caller owns `dst`; the handler assumes it has room for the
/// combined bytes plus the terminator, matching the C contract.
auto externStrcat(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    std::string combined(state.memory->cstring(static_cast<std::size_t>(args.arg0)));
    combined.append(state.memory->cstring(static_cast<std::size_t>(args.arg1)));
    if (!state.memory->writeString(static_cast<std::size_t>(args.arg0), combined))
        return false;
    result = args.arg0;
    return true;
}

/// Lexicographic comparison of two NUL-terminated strings, returning a
/// negative, zero, or positive value. C's `strcmp` returns the difference of
/// the first differing bytes (`(unsigned char)a - (unsigned char)b`, or the
/// final NUL comparison for a prefix), so the magnitude matches native libc.
/// Used by `soon/string` equality helpers.
auto externStrcmp(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    const std::string_view lhs = state.memory->cstring(static_cast<std::size_t>(args.arg0));
    const std::string_view rhs = state.memory->cstring(static_cast<std::size_t>(args.arg1));
    const std::size_t n        = std::min(lhs.size(), rhs.size());
    for (std::size_t i = 0; i < n; ++i) {
        const auto left  = static_cast<unsigned char>(lhs[i]);
        const auto right = static_cast<unsigned char>(rhs[i]);
        if (left != right) {
            result = static_cast<std::int64_t>(left) - static_cast<std::int64_t>(right);
            return true;
        }
    }
    // Equal over the shared prefix: the shorter string ends first, so its NUL
    // terminator is compared against the longer string's next byte, giving
    // `0 - rhs[n]` or `lhs[n] - 0` exactly as glibc does.
    if (lhs.size() < rhs.size())
        result = -static_cast<std::int64_t>(static_cast<unsigned char>(rhs[n]));
    else if (lhs.size() > rhs.size())
        result = static_cast<std::int64_t>(static_cast<unsigned char>(lhs[n]));
    else
        result = 0;
    return true;
}

/// Byte-wise comparison of two buffers over `count` (arg2) bytes. Unlike
/// `strncmp` this never stops at a NUL byte, matching `memcmp`.
auto externMemcmp(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    return compareBytes(state, args, /*stopAtNul=*/false, result);
}

/// Without a reader, `getchar` reports EOF. Host callbacks may instead deliver
/// a byte, EOF, or the dedicated cancellation signal.
auto externGetchar(RunState &state, const ExternCall &args, std::int64_t &result) -> bool {
    (void)args;
    result = state.io.readByte == nullptr ? -1 : state.io.readByte(state.io.context);
    if (result == -2) {
        state.status  = RunStatus::Cancelled;
        state.message = "execution cancelled while waiting for input";
        return false;
    }
    if (result < -1 || result > 255) {
        state.status  = RunStatus::Trap;
        state.message = "input callback returned a value outside the byte/EOF range";
        return false;
    }
    return true;
}

struct ExternEntry {
    std::string_view name;
    ExternHandler handler;
};

/// Validated FFI subset. Adding an extern here is the only change needed to
/// support it on both `CallExtern` and `CallExternRef`; anything absent traps
/// with a message naming the missing extern.
constexpr std::array<ExternEntry, 17> kValidatedExterns{{
    {"puts", externPuts},
    {"putchar", externPutchar},
    {"write_stdout", externWriteStdout},
    {"malloc", externMalloc},
    {"aligned_alloc", externAlignedAlloc},
    {"calloc", externCalloc},
    {"free", externFree},
    {"realloc", externRealloc},
    {"snprintf", externSnprintf},
    {"strlen", externStrlen},
    {"memcpy", externMemcpy},
    {"strncmp", externStrncmp},
    {"strcpy", externStrcpy},
    {"strcat", externStrcat},
    {"strcmp", externStrcmp},
    {"memcmp", externMemcmp},
    {"getchar", externGetchar},
}};

auto dispatchScalarExtern(RunState &state, std::string_view name, const ExternCall &args,
                          std::int64_t &result) -> bool {
    if (!hasSandboxAdapter(state, name)) {
        state.status  = RunStatus::SandboxViolation;
        state.message = "R10005: no sandbox adapter for extern '" + std::string(name) + "'";
        return false;
    }
    if (const auto *adapter = findSandboxAdapter(state, name);
        adapter != nullptr && adapter->invoke != nullptr) {
        const std::array<std::int64_t, 4> values{args.arg0, args.arg1, args.arg2, args.arg3};
        auto access = makeAdapterAccess(state);
        return adapter->invoke(access, name, values, result);
    }
    if (name == "zith_environment_runtime_supported") {
        result = 0;
        return true;
    }
    for (const auto &entry : kValidatedExterns) {
        if (entry.name == name)
            return entry.handler(state, args, result);
    }
    state.message = "unsupported extern '" + std::string(name) + "' in VM v2";
    return false;
}

auto executeNativeExternRange(NativeSimpleContext &context, const Instr &instr) -> bool {
    auto &state = *context.state;
    auto &regs = *context.regs;
    const auto base = static_cast<std::size_t>(instr.b);
    const auto count = static_cast<std::size_t>(instr.c);
    const auto name = state.module->externs[instr.imm];
    if (!hasSandboxAdapter(state, name)) {
        state.status = RunStatus::SandboxViolation;
        state.message = "R10005: no sandbox adapter for extern '" + std::string(name) + "'";
        return false;
    }
    const auto args = std::span<const int64_t>(regs.data() + base, count);
    if (const auto *adapter = findSandboxAdapter(state, name);
        adapter != nullptr && adapter->invoke != nullptr) {
        int64_t value = 0;
        auto access = makeAdapterAccess(state);
        return adapter->invoke(access, name, args, value) && setReg(regs, instr.a, value);
    }
    if (name != "printf" && name != "snprintf") {
        state.message = "unsupported extern '" + std::string(name) +
                        "' in VM v2 variadic call";
        return false;
    }
    if ((name == "printf" && count < 1) || (name == "snprintf" && count < 3))
        return false;

    std::string formatted;
    if (name == "printf") {
        const auto format = state.memory->cstring(static_cast<std::size_t>(args[0]));
        if (!formatVariadic(state, format, args, 1, formatted))
            return false;
        appendOutput(state, formatted);
        return setReg(regs, instr.a, static_cast<int64_t>(formatted.size()));
    } else {
        const auto buffer = args[0];
        const auto capacity = args[1];
        const auto format = state.memory->cstring(static_cast<std::size_t>(args[2]));
        if (!formatVariadic(state, format, args, 3, formatted))
            return false;
        // C's `snprintf` returns the untruncated length and writes nothing for
        // capacity 0, so the result must be captured before truncation.
        const auto fullSize = static_cast<int64_t>(formatted.size());
        if (capacity > 0) {
            if (formatted.size() >= static_cast<std::size_t>(capacity))
                formatted.resize(static_cast<std::size_t>(capacity) - 1U);
            if (!state.memory->writeString(static_cast<std::size_t>(buffer), formatted))
                return false;
        }
        return setReg(regs, instr.a, fullSize);
    }
}

/// Return false when the module does not satisfy v2's static shape invariants:
/// operands name existing registers/labels and every body has a valid trailing
/// opcode slot. Invalid guest IR traps before memory or I/O side effects.
auto validateFunctionShape(const Function &fn) -> bool {
    if (!fn.body.hasValidTrailingSlot())
        return false;
    for (std::size_t pc = 0; pc < fn.body.size(); ++pc) {
        const auto &instr  = fn.body[pc];
        const uint16_t dst = instr.a;
        const uint16_t lhs = instr.b;
        const uint16_t rhs = instr.c;

        if (instr.op > Op::LoadNullDyn)
            return false;
        switch (instr.op) {
        case Op::LoadConstI32:
        case Op::LoadConstI64:
        case Op::LoadConstI64FromPool:
        case Op::LoadConstF32:
        case Op::LoadConstF64:
        case Op::LoadString:
        case Op::LoadFnRef:
        case Op::LoadExternRef:
        case Op::LoadVtable:
        case Op::LoadNullDyn:
        case Op::Move:
        case Op::AllocBytes:
        case Op::MallocBytes:
            if (missingRegister(fn, dst, false))
                return false;
            if (instr.op == Op::Move) {
                if (missingRegister(fn, lhs, false))
                    return false;
            } else if (instr.op == Op::AllocBytes || instr.op == Op::MallocBytes) {
                if (missingRegister(fn, lhs, false) || missingRegister(fn, rhs, false))
                    return false;
            }
            break;
        case Op::StoreBytes:
            if (missingRegister(fn, dst, false))
                return false;
            break;
        case Op::StoreI64:
        case Op::StoreI8:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false))
                return false;
            break;
        case Op::LoadBytes:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false) ||
                missingRegister(fn, rhs, false))
                return false;
            break;
        case Op::LoadI64:
        case Op::LoadI8:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false))
                return false;
            break;
        case Op::IndexLoad:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false) ||
                missingRegister(fn, rhs, false) || instr.imm == 0 || instr.e > 7U ||
                ((instr.e & 2U) == 0U && (instr.e & 1U) == 0U && instr.d == 0U) ||
                ((instr.e & 1U) != 0U && missingRegister(fn, instr.d, false)))
                return false;
            break;
        case Op::FieldPtr:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false))
                return false;
            break;
        case Op::MakeSlice:
            if (missingRegister(fn, dst, true) || missingRegister(fn, lhs, false) ||
                missingRegister(fn, rhs, false))
                return false;
            break;
        case Op::SlicePtr:
        case Op::SliceLen:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, true))
                return false;
            break;
        case Op::MemCopy:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false) ||
                missingRegister(fn, rhs, false))
                return false;
            break;
        case Op::Add:
        case Op::Sub:
        case Op::Mul:
        case Op::Div:
        case Op::Rem:
        case Op::BitAnd:
        case Op::BitOr:
        case Op::BitXor:
        case Op::Shl:
        case Op::Shr:
        case Op::Neg:
        case Op::Not:
        case Op::BitNot:
        case Op::Eq:
        case Op::Ne:
        case Op::Lt:
        case Op::Le:
        case Op::Gt:
        case Op::Ge:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false) ||
                missingRegister(fn, rhs, false))
                return false;
            break;
        case Op::CallExtern:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false) ||
                missingRegister(fn, rhs, false) || missingRegister(fn, instr.d, false) ||
                missingRegister(fn, instr.e, false))
                return false;
            break;
        case Op::CallFn:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false) ||
                missingRegister(fn, rhs, false))
                return false;
            break;
        case Op::CallRange:
        case Op::TailCallRange:
            if (instr.op == Op::CallRange && missingRegister(fn, dst, false))
                return false;
            if (instr.c > 0) {
                const auto last = static_cast<uint32_t>(instr.b) + instr.c - 1U;
                if (last > std::numeric_limits<uint16_t>::max() ||
                    missingRegister(fn, instr.b, false) ||
                    missingRegister(fn, static_cast<uint16_t>(last), false))
                    return false;
            }
            break;
        case Op::CallExternRange:
            if (missingRegister(fn, dst, false))
                return false;
            if (instr.c > 0) {
                const auto last = static_cast<uint32_t>(instr.b) + instr.c - 1U;
                if (last > std::numeric_limits<uint16_t>::max() ||
                    missingRegister(fn, instr.b, false) ||
                    missingRegister(fn, static_cast<uint16_t>(last), false))
                    return false;
            }
            break;
        case Op::CallRangeFnRef:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false))
                return false;
            if (instr.d > 0) {
                const auto last = static_cast<uint32_t>(instr.c) + instr.d - 1U;
                if (last > std::numeric_limits<uint16_t>::max() ||
                    missingRegister(fn, instr.c, false) ||
                    missingRegister(fn, static_cast<uint16_t>(last), false))
                    return false;
            }
            break;
        case Op::CallExternRef:
        case Op::CallFnRef:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false) ||
                missingRegister(fn, rhs, false) || missingRegister(fn, instr.imm, false))
                return false;
            break;
        case Op::Ret:
            if (missingRegister(fn, dst, false))
                return false;
            break;
        case Op::Branch:
            if (missingRegister(fn, lhs, false) || invalidJumpTarget(fn, instr))
                return false;
            break;
        case Op::Branch2:
            if (missingRegister(fn, lhs, false) || invalidJumpTarget(fn, instr) ||
                instr.d >= fn.body.size())
                return false;
            break;
        case Op::Jump:
            if (invalidJumpTarget(fn, instr))
                return false;
            break;
        case Op::NullDeref:
        case Op::Trap:
        case Op::Panic:
            break;
        case Op::NumericCast:
            if (missingRegister(fn, dst, false) || missingRegister(fn, lhs, false))
                return false;
            break;
        }
    }
    return true;
}

auto runFunction(RunState &state, const Function &fn, std::vector<int64_t> &regs)
    -> FunctionReturn {
    const Function *currentFunction = &fn;
    for (;;) {
        const Function *tailTarget = nullptr;
        std::vector<int64_t> tailRegs;
        {
            Frame frame(*state.memory);

            if (regs.size() < currentFunction->regCount)
                regs.resize(currentFunction->regCount, 0);

            std::size_t pc = 0;
            while (pc < currentFunction->body.size()) {
                if (state.status != RunStatus::Ok)
                    return {false, 0};
                state.lastFunction    = currentFunction->name;
                state.lastInstruction = pc;
                const auto &instr     = currentFunction->body[pc];
                if (state.sandbox != nullptr) {
                    if (state.instructions >= state.sandbox->maxInstructions) {
                        state.status  = RunStatus::SandboxViolation;
                        state.message = "R10005: sandbox instruction limit exceeded";
                        return {false, 0};
                    }
                    if (std::chrono::steady_clock::now() >= state.deadline) {
                        state.status  = RunStatus::SandboxViolation;
                        state.message = "R10005: sandbox wall-clock timeout exceeded";
                        return {false, 0};
                    }
                    ++state.instructions;
                }
                const uint16_t dst = instr.a;
                const uint16_t lhs = instr.b;
                const uint16_t rhs = instr.c;

                if (state.sandbox == nullptr && isNativeSimpleOpcode(instr.op)) {
                    const auto runner = nativeDispatchRunner.load(std::memory_order_acquire);
                    if (runner != nullptr) {
                        NativeSimpleContext context{&state, currentFunction, &regs, &pc};
                        (void)runner(&context, static_cast<int32_t>(instr.op));
                        if (!context.ok)
                            return {false, 0};
                        if (context.returned)
                            return {true, context.returnValue, context.hasAux, context.aux};
                        continue;
                    }
                }

                switch (instr.op) {
                case Op::LoadConstI32:
                case Op::LoadConstI64:
                    if (!setReg(regs, dst, instr.imm))
                        return {false, 0};
                    pc++;
                    break;
                case Op::LoadConstI64FromPool:
                    if (instr.imm >= state.module->i64Constants.size() ||
                        !setReg(regs, dst, state.module->i64Constants[instr.imm]))
                        return {false, 0};
                    pc++;
                    break;
                case Op::LoadConstF32:
                case Op::LoadConstF64: {
                    if (instr.imm >= state.module->f64Constants.size())
                        return {false, 0};
                    int64_t bits = 0;
                    std::memcpy(&bits, &state.module->f64Constants[instr.imm], sizeof(bits));
                    if (!setReg(regs, dst, bits))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::LoadString:
                    if (instr.imm >= state.stringAddresses.size())
                        return {false, 0};
                    if (!setReg(regs, dst, static_cast<int64_t>(state.stringAddresses[instr.imm])))
                        return {false, 0};
                    pc++;
                    break;
                case Op::LoadFnRef:
                    if (instr.imm >= state.module->functions.size())
                        return {false, 0};
                    if (!setReg(regs, dst, instr.imm))
                        return {false, 0};
                    pc++;
                    break;
                case Op::LoadExternRef:
                    if (instr.imm >= state.module->externs.size())
                        return {false, 0};
                    if (!setReg(regs, dst, instr.imm))
                        return {false, 0};
                    pc++;
                    break;
                case Op::LoadVtable:
                    if (instr.imm >= state.vtableAddresses.size())
                        return {false, 0};
                    if (!setReg(regs, dst, static_cast<int64_t>(state.vtableAddresses[instr.imm])))
                        return {false, 0};
                    pc++;
                    break;
                case Op::LoadNullDyn:
                    if (!setReg(regs, dst, static_cast<int64_t>(state.nullDynAddress)))
                        return {false, 0};
                    pc++;
                    break;
                case Op::Move:
                    if (!setReg(regs, dst, getReg(regs, lhs)))
                        return {false, 0};
                    pc++;
                    break;
                case Op::AllocBytes:
                case Op::MallocBytes: {
                    const std::size_t count  = static_cast<std::size_t>(getReg(regs, lhs));
                    const std::size_t align  = static_cast<std::size_t>(getReg(regs, rhs));
                    const std::size_t offset = instr.op == Op::AllocBytes
                                                   ? state.memory->allocBytes(count, align)
                                                   : state.memory->mallocBytes(count, align);
                    if (offset == allocationFailure)
                        return {false, 0};
                    if (!setReg(regs, dst, static_cast<int64_t>(offset)))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::StoreBytes: {
                    if (instr.imm >= state.module->strings.size())
                        return {false, 0};
                    const std::string_view text = state.module->strings[instr.imm];
                    const std::size_t offset    = static_cast<std::size_t>(getReg(regs, dst));
                    std::vector<uint8_t> bytes(text.begin(), text.end());
                    if (!state.memory->write(offset, bytes))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::StoreI64: {
                    const auto offset = static_cast<std::size_t>(getReg(regs, dst));
                    const auto value  = static_cast<std::uint64_t>(getReg(regs, lhs));
                    std::array<std::uint8_t, sizeof(value)> bytes{};
                    for (std::size_t i = 0; i < bytes.size(); ++i)
                        bytes[i] = static_cast<std::uint8_t>(value >> (i * 8U));
                    if (!state.memory->write(offset, bytes))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::StoreI8: {
                    const auto offset = static_cast<std::size_t>(getReg(regs, dst));
                    const std::array<std::uint8_t, 1> bytes{
                        static_cast<std::uint8_t>(getReg(regs, lhs))};
                    if (!state.memory->write(offset, bytes))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::LoadBytes: {
                    const std::size_t offset = static_cast<std::size_t>(getReg(regs, lhs));
                    const std::size_t count  = static_cast<std::size_t>(getReg(regs, rhs));
                    auto bytes               = state.memory->read(offset, count);
                    if (bytes.size() != count)
                        return {false, 0};
                    int64_t value = 0;
                    for (std::size_t i = 0; i < count && i < sizeof(value); ++i)
                        value = (value << 8) | bytes[i];
                    if (!setReg(regs, dst, value))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::LoadI64: {
                    const auto offset = static_cast<std::size_t>(getReg(regs, lhs));
                    const auto bytes  = state.memory->read(offset, sizeof(std::uint64_t));
                    if (bytes.size() != sizeof(std::uint64_t))
                        return {false, 0};
                    std::uint64_t value = 0;
                    for (std::size_t i = 0; i < bytes.size(); ++i)
                        value |= static_cast<std::uint64_t>(bytes[i]) << (i * 8U);
                    if (!setReg(regs, dst, static_cast<std::int64_t>(value)))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::LoadI8: {
                    const auto offset = static_cast<std::size_t>(getReg(regs, lhs));
                    const auto bytes  = state.memory->read(offset, 1U);
                    if (bytes.size() != 1U || !setReg(regs, dst, bytes[0]))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::IndexLoad: {
                    const auto index         = getReg(regs, rhs);
                    const bool raw           = (instr.e & 2U) != 0U;
                    const bool addressResult = (instr.e & 4U) != 0U;
                    if (index < 0)
                        return {false, 0};
                    if (!raw) {
                        const auto signedSize =
                            (instr.e & 1U) != 0U ? getReg(regs, instr.d) : instr.d;
                        if (signedSize < 0 || static_cast<std::uint64_t>(index) >=
                                                  static_cast<std::uint64_t>(signedSize))
                            return {false, 0};
                    }
                    const auto base = getReg(regs, lhs);
                    if (base < 0)
                        return {false, 0};
                    const auto element       = static_cast<std::uint64_t>(instr.imm);
                    const auto unsignedIndex = static_cast<std::uint64_t>(index);
                    const auto baseOffset    = static_cast<std::uint64_t>(base);
                    if (unsignedIndex > (std::numeric_limits<std::uint64_t>::max() / element))
                        return {false, 0};
                    const auto relative = unsignedIndex * element;
                    if (baseOffset > std::numeric_limits<std::uint64_t>::max() - relative)
                        return {false, 0};
                    const auto address = baseOffset + relative;
                    const auto offset  = static_cast<std::size_t>(address);
                    if (static_cast<std::uint64_t>(offset) != address)
                        return {false, 0};
                    if (addressResult) {
                        if (!setReg(regs, dst, static_cast<std::int64_t>(address)))
                            return {false, 0};
                        pc++;
                        break;
                    }
                    const auto bytes = state.memory->read(offset, sizeof(std::uint64_t));
                    if (bytes.size() != sizeof(std::uint64_t))
                        return {false, 0};
                    std::uint64_t value = 0;
                    for (std::size_t i = 0; i < bytes.size(); ++i)
                        value |= static_cast<std::uint64_t>(bytes[i]) << (i * 8U);
                    if (!setReg(regs, dst, static_cast<std::int64_t>(value)))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::FieldPtr: {
                    const std::size_t base = static_cast<std::size_t>(getReg(regs, lhs));
                    if (!setReg(regs, dst, static_cast<int64_t>(base + instr.imm)))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::MakeSlice:
                    if (!setReg(regs, dst, getReg(regs, lhs)))
                        return {false, 0};
                    if (!setReg(regs, static_cast<uint16_t>(dst + 1), getReg(regs, rhs)))
                        return {false, 0};
                    pc++;
                    break;
                case Op::SlicePtr:
                    if (lhs + 1 >= regs.size())
                        return {false, 0};
                    if (!setReg(regs, dst, regs[lhs]))
                        return {false, 0};
                    pc++;
                    break;
                case Op::SliceLen:
                    if (lhs + 1 >= regs.size())
                        return {false, 0};
                    if (!setReg(regs, dst, regs[lhs + 1]))
                        return {false, 0};
                    pc++;
                    break;
                case Op::MemCopy: {
                    const std::size_t dstOff = static_cast<std::size_t>(getReg(regs, dst));
                    const std::size_t srcOff = static_cast<std::size_t>(getReg(regs, lhs));
                    const std::size_t count  = static_cast<std::size_t>(getReg(regs, rhs));
                    if (!state.memory->copy(dstOff, srcOff, count))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::Add:
                case Op::Sub:
                case Op::Mul:
                case Op::Div:
                case Op::Rem:
                case Op::BitAnd:
                case Op::BitOr:
                case Op::BitXor:
                case Op::Shl:
                case Op::Shr: {
                    if (isF64Register(fn, lhs) &&
                        (instr.op == Op::Add || instr.op == Op::Sub || instr.op == Op::Mul ||
                         instr.op == Op::Div || instr.op == Op::Rem)) {
                        const double left  = getF64Register(regs, lhs);
                        const double right = getF64Register(regs, rhs);
                        double result      = 0;
                        if (instr.op == Op::Add)
                            result = left + right;
                        else if (instr.op == Op::Sub)
                            result = left - right;
                        else if (instr.op == Op::Mul)
                            result = left * right;
                        else if (instr.op == Op::Div)
                            result = left / right;
                        else
                            result = std::fmod(left, right);
                        if (!setReg(regs, dst, f64RegisterBits(result)))
                            return {false, 0};
                    } else {
                        const int64_t left  = getReg(regs, lhs);
                        const int64_t right = getReg(regs, rhs);
                        int64_t result      = 0;
                        const bool is_unsigned = (instr.e & 1U) != 0U;
                        if (instr.op == Op::Div || instr.op == Op::Rem) {
                            if (right == 0)
                                return {false, 0};
                            if (is_unsigned) {
                                const auto uleft  = static_cast<uint64_t>(left);
                                const auto uright = static_cast<uint64_t>(right);
                                result = static_cast<int64_t>(
                                    instr.op == Op::Div ? uleft / uright : uleft % uright);
                            } else {
                                result = instr.op == Op::Div ? left / right : left % right;
                            }
                        } else if (instr.op == Op::Add) {
                            result = left + right;
                        } else if (instr.op == Op::Sub) {
                            result = left - right;
                        } else if (instr.op == Op::Mul) {
                            result = left * right;
                        } else if (instr.op == Op::BitAnd) {
                            result = left & right;
                        } else if (instr.op == Op::BitOr) {
                            result = left | right;
                        } else if (instr.op == Op::BitXor) {
                            result = left ^ right;
                        } else if (instr.op == Op::Shl) {
                            result = left << (right & 63);
                        } else if (is_unsigned) {
                            result =
                                static_cast<int64_t>(static_cast<uint64_t>(left) >> (right & 63));
                        } else {
                            result = left >> (right & 63);
                        }
                        if (!setReg(regs, dst, wrapArithResult(result, instr.e)))
                            return {false, 0};
                    }
                    pc++;
                    break;
                }
                case Op::Neg: {
                    const int64_t result = isF64Register(fn, lhs)
                                               ? f64RegisterBits(-getF64Register(regs, lhs))
                                               : wrapArithResult(-getReg(regs, lhs), instr.e);
                    if (!setReg(regs, dst, result))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::Not:
                    if (!setReg(regs, dst, getReg(regs, lhs) == 0 ? 1 : 0))
                        return {false, 0};
                    pc++;
                    break;
                case Op::BitNot:
                    if (!setReg(regs, dst, wrapArithResult(~getReg(regs, lhs), instr.e)))
                        return {false, 0};
                    pc++;
                    break;
                case Op::Eq:
                case Op::Ne:
                case Op::Lt:
                case Op::Le:
                case Op::Gt:
                case Op::Ge: {
                    bool result = false;
                    if (isF64Register(fn, lhs) && isF64Register(fn, rhs)) {
                        const double left  = getF64Register(regs, lhs);
                        const double right = getF64Register(regs, rhs);
                        switch (instr.op) {
                        case Op::Eq:
                            result = left <= right && left >= right;
                            break;
                        case Op::Ne:
                            result = !(left <= right && left >= right);
                            break;
                        case Op::Lt:
                            result = left < right;
                            break;
                        case Op::Le:
                            result = left <= right;
                            break;
                        case Op::Gt:
                            result = left > right;
                            break;
                        case Op::Ge:
                            result = left >= right;
                            break;
                        default:
                            break;
                        }
                    } else {
                        const int64_t left  = getReg(regs, lhs);
                        const int64_t right = getReg(regs, rhs);
                        const bool is_unsigned = (instr.e & 1U) != 0U;
                        const auto uleft  = static_cast<uint64_t>(left);
                        const auto uright = static_cast<uint64_t>(right);
                        switch (instr.op) {
                        case Op::Eq:
                            result = left == right;
                            break;
                        case Op::Ne:
                            result = left != right;
                            break;
                        case Op::Lt:
                            result = is_unsigned ? uleft < uright : left < right;
                            break;
                        case Op::Le:
                            result = is_unsigned ? uleft <= uright : left <= right;
                            break;
                        case Op::Gt:
                            result = is_unsigned ? uleft > uright : left > right;
                            break;
                        case Op::Ge:
                            result = is_unsigned ? uleft >= uright : left >= right;
                            break;
                        default:
                            break;
                        }
                    }
                    if (!setReg(regs, dst, result ? 1 : 0))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::CallExtern: {
                    if (instr.imm >= state.module->externs.size())
                        return {false, 0};
                    const std::string_view name = state.module->externs[instr.imm];
                    const ExternCall args{getReg(regs, lhs), getReg(regs, rhs),
                                          getReg(regs, instr.d), getReg(regs, instr.e)};
                    std::int64_t result = 0;
                    if (!dispatchScalarExtern(state, name, args, result))
                        return {false, 0};
                    if (!setReg(regs, dst, result))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::CallExternRange: {
                    if (instr.imm >= state.module->externs.size())
                        return {false, 0};
                    const auto base  = static_cast<std::size_t>(instr.b);
                    const auto count = static_cast<std::size_t>(instr.c);
                    if (base > regs.size() || count > regs.size() - base)
                        return {false, 0};
                    const std::string_view name = state.module->externs[instr.imm];
                    if (!hasSandboxAdapter(state, name)) {
                        state.status = RunStatus::SandboxViolation;
                        state.message =
                            "R10005: no sandbox adapter for extern '" + std::string(name) + "'";
                        return {false, 0};
                    }
                    if (const auto *adapter = findSandboxAdapter(state, name);
                        adapter != nullptr && adapter->invoke != nullptr) {
                        std::int64_t value = 0;
                        auto access        = makeAdapterAccess(state);
                        if (!adapter->invoke(
                                access, name,
                                std::span<const std::int64_t>(regs.data() + base, count), value) ||
                            !setReg(regs, dst, value))
                            return {false, 0};
                        pc++;
                        break;
                    }
                    if (name != "printf" && name != "snprintf") {
                        state.message =
                            "unsupported extern '" + std::string(name) + "' in VM v2 variadic call";
                        return {false, 0};
                    }
                    if ((name == "printf" && count < 1) || (name == "snprintf" && count < 3))
                        return {false, 0};

                    const auto args = std::span<const int64_t>(regs.data() + base, count);
                    std::string formatted;
                    if (name == "printf") {
                        const auto format =
                            state.memory->cstring(static_cast<std::size_t>(args[0]));
                        if (!formatVariadic(state, format, args, 1, formatted))
                            return {false, 0};
                        appendOutput(state, formatted);
                        if (!setReg(regs, dst, static_cast<int64_t>(formatted.size())))
                            return {false, 0};
                        pc++;
                        break;
                    } else {
                        const auto buffer   = args[0];
                        const auto capacity = args[1];
                        const auto format =
                            state.memory->cstring(static_cast<std::size_t>(args[2]));
                        if (!formatVariadic(state, format, args, 3, formatted))
                            return {false, 0};
                        // C's `snprintf` returns the untruncated length and
                        // writes nothing for capacity 0.
                        const auto fullSize = static_cast<int64_t>(formatted.size());
                        if (capacity > 0) {
                            if (formatted.size() >= static_cast<std::size_t>(capacity))
                                formatted.resize(static_cast<std::size_t>(capacity) - 1U);
                            if (!state.memory->writeString(static_cast<std::size_t>(buffer),
                                                           formatted))
                                return {false, 0};
                        }
                        if (!setReg(regs, dst, fullSize))
                            return {false, 0};
                        pc++;
                        break;
                    }
                }
                case Op::CallExternRef: {
                    const int64_t ref = getReg(regs, lhs);
                    if (ref < 0 || static_cast<std::size_t>(ref) >= state.module->externs.size())
                        return {false, 0};
                    const std::string_view name =
                        state.module->externs[static_cast<std::size_t>(ref)];
                    const ExternCall args{getReg(regs, rhs), getReg(regs, instr.imm),
                                          getReg(regs, instr.d), getReg(regs, instr.e)};
                    std::int64_t result = 0;
                    if (!dispatchScalarExtern(state, name, args, result))
                        return {false, 0};
                    if (!setReg(regs, dst, result))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::CallFn: {
                    if (instr.imm >= state.module->functions.size())
                        return {false, 0};
                    const auto *callee = &state.module->functions[instr.imm];
                    std::vector<int64_t> calleeRegs(callee->regCount, 0);
                    if (callee->paramCount > 0)
                        calleeRegs[0] = getReg(regs, lhs);
                    if (callee->paramCount > 1)
                        calleeRegs[1] = getReg(regs, rhs);
                    const auto result = runFunction(state, *callee, calleeRegs);
                    if (!result.ok)
                        return {false, 0};
                    if (!setReg(regs, dst, result.value))
                        return {false, 0};
                    if (result.hasAux && !setReg(regs, static_cast<uint16_t>(dst + 1), result.aux))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::CallRange: {
                    if (instr.imm >= state.module->functions.size())
                        return {false, 0};
                    const auto *callee = &state.module->functions[instr.imm];
                    std::vector<int64_t> calleeRegs(callee->regCount, 0);
                    const std::size_t count = std::min<std::size_t>(instr.c, callee->paramCount);
                    for (std::size_t i = 0; i < count; ++i) {
                        calleeRegs[i] = getReg(regs, static_cast<uint16_t>(instr.b + i));
                    }
                    const auto result = runFunction(state, *callee, calleeRegs);
                    if (!result.ok)
                        return {false, 0};
                    if (!setReg(regs, dst, result.value))
                        return {false, 0};
                    if (result.hasAux && !setReg(regs, static_cast<uint16_t>(dst + 1), result.aux))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::TailCallRange: {
                    if (instr.imm >= state.module->functions.size())
                        return {false, 0};
                    const auto *callee = &state.module->functions[instr.imm];
                    if (instr.c != callee->paramCount || callee->paramCount > callee->regCount)
                        return {false, 0};
                    tailRegs.assign(callee->regCount, 0);
                    for (std::size_t i = 0; i < instr.c; ++i)
                        tailRegs[i] = getReg(regs, static_cast<uint16_t>(instr.b + i));
                    tailTarget = callee;
                    pc         = currentFunction->body.size();
                    break;
                }
                case Op::CallFnRef: {
                    const int64_t ref = getReg(regs, lhs);
                    if (ref < 0 || static_cast<std::size_t>(ref) >= state.module->functions.size())
                        return {false, 0};
                    const auto *callee = &state.module->functions[static_cast<std::size_t>(ref)];
                    std::vector<int64_t> calleeRegs(callee->regCount, 0);
                    if (callee->paramCount > 0)
                        calleeRegs[0] = getReg(regs, rhs);
                    if (callee->paramCount > 1)
                        calleeRegs[1] = getReg(regs, instr.imm);
                    const auto result = runFunction(state, *callee, calleeRegs);
                    if (!result.ok)
                        return {false, 0};
                    if (!setReg(regs, dst, result.value))
                        return {false, 0};
                    if (result.hasAux && !setReg(regs, static_cast<uint16_t>(dst + 1), result.aux))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::CallRangeFnRef: {
                    const int64_t ref = getReg(regs, lhs);
                    if (ref < 0 || static_cast<std::size_t>(ref) >= state.module->functions.size())
                        return {false, 0};
                    const auto *callee = &state.module->functions[static_cast<std::size_t>(ref)];
                    if (instr.d != callee->paramCount || callee->paramCount > callee->regCount)
                        return {false, 0};
                    std::vector<int64_t> calleeRegs(callee->regCount, 0);
                    for (std::size_t i = 0; i < instr.d; ++i) {
                        calleeRegs[i] = getReg(regs, static_cast<uint16_t>(instr.c + i));
                    }
                    const auto result = runFunction(state, *callee, calleeRegs);
                    if (!result.ok)
                        return {false, 0};
                    if (!setReg(regs, dst, result.value))
                        return {false, 0};
                    if (result.hasAux && !setReg(regs, static_cast<uint16_t>(dst + 1), result.aux))
                        return {false, 0};
                    pc++;
                    break;
                }
                case Op::Ret: {
                    const int64_t value = getReg(regs, dst);
                    if (currentFunction->returnsSlice)
                        return {true, value, true, getReg(regs, static_cast<uint16_t>(dst + 1))};
                    return {true, value};
                }
                case Op::Branch:
                    if (getReg(regs, lhs) != 0)
                        pc = instr.imm;
                    else
                        pc++;
                    break;
                case Op::Branch2:
                    pc = getReg(regs, lhs) != 0 ? instr.imm : instr.d;
                    break;
                case Op::Jump:
                    pc = instr.imm;
                    break;
                case Op::NullDeref:
                    state.message = "R10003: optional value is null";
                    return {false, 0};
                case Op::Panic:
                    state.message = "R" + std::to_string(instr.imm);
                    return {false, 0};
                case Op::NumericCast:
                    if (!setReg(regs, dst, applyNumericCast(getReg(regs, lhs), instr.imm, instr.d)))
                        return {false, 0};
                    pc++;
                    break;
                case Op::Trap:
                    return {false, 0};
                }
            }
            if (tailTarget == nullptr)
                return {false, 0};
        }
        currentFunction = tailTarget;
        regs            = std::move(tailRegs);
    }
}

} // namespace

void installNativeDispatchRunner(NativeDispatchRunner runner) noexcept {
    nativeDispatchRunner.store(runner, std::memory_order_release);
}

extern "C" int32_t zith_vm_execute_simple(void *context, int32_t expectedOpcode) {
    if (context == nullptr)
        return -1;
    return executeNativeSimple(*static_cast<NativeSimpleContext *>(context), expectedOpcode);
}

auto builtinSandboxAdapters() noexcept -> std::span<const ExternAdapter> {
    static constexpr std::array adapters{
        ExternAdapter{"puts"},
        ExternAdapter{"putchar"},
        ExternAdapter{"write_stdout"},
        ExternAdapter{"malloc"},
        ExternAdapter{"aligned_alloc"},
        ExternAdapter{"calloc"},
        ExternAdapter{"free"},
        ExternAdapter{"realloc"},
        ExternAdapter{"snprintf"},
        ExternAdapter{"strlen"},
        ExternAdapter{"memcpy"},
        ExternAdapter{"strncmp"},
        ExternAdapter{"strcpy"},
        ExternAdapter{"strcat"},
        ExternAdapter{"strcmp"},
        ExternAdapter{"memcmp"},
        ExternAdapter{"getchar"},
        ExternAdapter{"printf"},
        ExternAdapter{"zith_environment_runtime_supported"},
    };
    return adapters;
}

Vm::Vm(std::size_t linearMemoryCapacity) : memory_(linearMemoryCapacity) {}

auto Vm::runMain(const Module &module, IoCallbacks io, const SandboxOptions *sandbox) -> RunResult {
    if (sandbox != nullptr && (sandbox->maxInstructions == 0 || sandbox->maxOutputBytes == 0 ||
                               sandbox->timeout <= std::chrono::milliseconds::zero())) {
        return {RunStatus::SandboxViolation, 0, "R10005: sandbox limits must be positive", {}};
    }
    RunResult result;
    const auto *main = findFunction(module, "main");
    if (main == nullptr) {
        result.status  = RunStatus::MissingMain;
        result.message = "the typed IR has no main function";
        return result;
    }
    for (const auto &fn : module.functions) {
        if (!validateFunctionShape(fn)) {
            result.status  = RunStatus::Trap;
            result.message = "invalid typed IR shape";
            return result;
        }
    }

    RunState state;
    state.module  = &module;
    state.memory  = &memory_;
    state.io      = io;
    state.sandbox = sandbox;
    if (sandbox != nullptr)
        state.deadline = std::chrono::steady_clock::now() + sandbox->timeout;
    // String and vtable constants are allocated once at the bottom of the
    // linear memory, below every frame. Restore the pre-run watermark after the
    // main frame returns so these constants do not break the invariant that a
    // returned (or trapped) frame leaves the arena empty.
    const std::size_t moduleConstantsWatermark = memory_.arenaWatermark();
    state.stringAddresses.reserve(module.strings.size());
    for (std::size_t i = 0; i < module.strings.size(); ++i) {
        const std::string_view text = module.strings[i];
        const std::size_t offset    = memory_.allocBytes(text.size() + 1, 1);
        if (offset == allocationFailure) {
            result.status  = RunStatus::Oom;
            result.message = "cannot materialize string constants";
            return result;
        }
        std::vector<uint8_t> bytes(text.begin(), text.end());
        bytes.push_back(0);
        if (!memory_.write(offset, bytes)) {
            result.status  = RunStatus::Trap;
            result.message = "cannot write string constant";
            return result;
        }
        state.stringAddresses.push_back(offset);
    }
    // Materialize one shared vtable block per module table entry. Every `dyn`
    // value that names this vtable stores the same address, so `dyn == dyn`
    // compares identity (matching native's shared vtable global) rather than
    // two per-`MakeDyn` copies. Each slot holds a function index (a `FnRef`).
    // The shared all-zero fat-pointer block is the `?dyn T` None sentinel;
    // allocate it first so it is a valid, readable 16-byte region.
    {
        const std::size_t offset = memory_.allocBytes(16U, 8);
        if (offset == allocationFailure) {
            result.status  = RunStatus::Oom;
            result.message = "cannot materialize the null dyn block";
            return result;
        }
        const std::array<std::uint8_t, 16> zeros{};
        if (!memory_.write(offset, zeros)) {
            result.status  = RunStatus::Trap;
            result.message = "cannot zero the null dyn block";
            return result;
        }
        state.nullDynAddress = offset;
    }
    state.vtableAddresses.reserve(module.vtableSlots.size());
    for (const auto &slots : module.vtableSlots) {
        const auto count = std::max<std::size_t>(slots.size(), 1U) * sizeof(std::uint64_t);
        const std::size_t offset = memory_.allocBytes(count, 8);
        if (offset == allocationFailure) {
            result.status  = RunStatus::Oom;
            result.message = "cannot materialize vtable constants";
            return result;
        }
        for (std::size_t slot = 0; slot < slots.size(); ++slot) {
            const std::uint64_t functionIndex = slots[slot];
            std::array<std::uint8_t, sizeof(functionIndex)> bytes{};
            for (std::size_t i = 0; i < bytes.size(); ++i)
                bytes[i] = static_cast<std::uint8_t>(functionIndex >> (i * 8U));
            if (!memory_.write(offset + slot * sizeof(functionIndex), bytes)) {
                result.status  = RunStatus::Trap;
                result.message = "cannot write vtable constant";
                return result;
            }
        }
        state.vtableAddresses.push_back(offset);
    }
    std::vector<int64_t> regs(main->regCount, 0);
    const auto outcome = runFunction(state, *main, regs);
    // Drop the module constants again so `arenaWatermark()` (and `size()`)
    // reflect only the returned main frame, matching the pre-vtable behavior.
    memory_.restoreArena(moduleConstantsWatermark);
    result.output      = state.output.take();
    if (!outcome.ok) {
        result.status  = state.status == RunStatus::Ok ? RunStatus::Trap : state.status;
        result.message = state.message.empty()
                             ? std::string(statusText(result.status)) + " in " +
                                   std::string(state.lastFunction) + " at instruction " +
                                   std::to_string(state.lastInstruction)
                             : state.message;
        return result;
    }

    result.status   = RunStatus::Ok;
    result.exitCode = outcome.value;
    return result;
}

} // namespace zith::vm
