// Register-based interpreter with switch dispatch (the C++ side of the
// interpreter comparison). Registers are u64; the instruction set is a small
// arithmetic core plus a single PRINT instruction.
//
// The program computes sum(i*i for i in 1..=N) and prints the low 64 bits.
// N is read from stdin as decimal, so the workload cannot be constant-folded;
// with empty stdin it falls back to the built-in default.
#include <cstdint>
#include <cstdio>

namespace {

enum Op : std::uint64_t {
    kHalt  = 0,
    kLoadI = 1,
    kAdd   = 2,
    kAddI  = 3,
    kSub   = 4,
    kMul   = 5,
    kPrint = 6,
    kJnz   = 7,
    kJmp   = 8,
};

struct Instr {
    std::uint64_t op;
    std::uint64_t rd;
    std::uint64_t ra;
    std::uint64_t rb;
    std::uint64_t imm;
};

constexpr std::uint64_t kDefaultIterations = 1000;
constexpr std::size_t kRegisterCount       = 16;

// Reads an unsigned decimal from stdin; returns `fallback` when no digit is
// present (empty stdin or EOF).
std::uint64_t readIterations(std::uint64_t fallback) {
    std::uint64_t value = 0;
    bool sawDigit       = false;
    for (int c = std::getchar(); c >= '0' && c <= '9'; c = std::getchar()) {
        value    = value * 10U + static_cast<std::uint64_t>(c - '0');
        sawDigit = true;
    }
    return sawDigit ? value : fallback;
}

// sum(i*i for i in 1..=n) in the program below; imm holds n.
Instr *buildProgram(std::uint64_t n) {
    static Instr program[10] = {
        {kLoadI, 0, 0, 0, 0}, // r0 = n
        {kLoadI, 1, 0, 0, 0}, // r1 = 0   (accumulator)
        {kLoadI, 2, 0, 0, 0}, // r2 = n   (counter)
        {kLoadI, 4, 0, 0, 1}, // r4 = 1   (step)
        {kMul, 3, 2, 2, 0},   // r3 = r2 * r2
        {kAdd, 1, 1, 3, 0},   // r1 = r1 + r3
        {kSub, 2, 2, 4, 0},   // r2 = r2 - 1
        {kJnz, 2, 0, 0, 4},   // if r2 != 0 goto 4
        {kPrint, 1, 0, 0, 0}, // print r1
        {kHalt, 0, 0, 0, 0},
    };
    program[0].imm = n;
    program[2].imm = n;
    return program;
}

// The interpreter loop: one `switch` over the opcode, exactly the shape the
// Zith-- side replaces with `state` handlers.
std::uint64_t run(const Instr *program, std::uint64_t *regs) {
    std::uint64_t pc = 0;
    for (;;) {
        const Instr &insn = program[pc];
        switch (insn.op) {
        case kHalt:
            return regs[0];
        case kLoadI:
            regs[insn.rd] = insn.imm;
            pc += 1;
            break;
        case kAdd:
            regs[insn.rd] = regs[insn.ra] + regs[insn.rb];
            pc += 1;
            break;
        case kAddI:
            regs[insn.rd] = regs[insn.ra] + insn.imm;
            pc += 1;
            break;
        case kSub:
            regs[insn.rd] = regs[insn.ra] - regs[insn.rb];
            pc += 1;
            break;
        case kMul:
            regs[insn.rd] = regs[insn.ra] * regs[insn.rb];
            pc += 1;
            break;
        case kPrint:
            std::printf("%llu\n", static_cast<unsigned long long>(regs[insn.rd]));
            pc += 1;
            break;
        case kJnz:
            pc = (regs[insn.rd] != 0) ? insn.imm : pc + 1;
            break;
        case kJmp:
            pc = insn.imm;
            break;
        default:
            return regs[0];
        }
    }
}

} // namespace

int main() {
    const std::uint64_t n              = readIterations(kDefaultIterations);
    const Instr *program               = buildProgram(n);
    std::uint64_t regs[kRegisterCount] = {};
    run(program, regs);
    return 0;
}
