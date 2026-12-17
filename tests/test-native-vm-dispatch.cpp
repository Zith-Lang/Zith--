#include "test-common.hpp"
#include "vm/native-vm-dispatch-trampoline.hpp"
#include "vm/vm-v2.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace zith;

extern "C" int32_t zith_direct_state_run(uint8_t *stream);

namespace {

auto makeScalarModule(memory::Arena &arena, bool appendTrap) -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.paramCount = 0;
    main.returnType = vm::ValueType::I32;
    main.regCount   = appendTrap ? 8 : 6;
    for (uint16_t i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I32);

    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 0, 20));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 22));
    main.body.push(vm::Instr::simple(vm::Op::Add, 2, 0, 1));
    main.body.push(vm::Instr::simple(vm::Op::Move, 3, 2));
    main.body.push(vm::Instr::simple(vm::Op::Sub, 4, 3, 0));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 5, 20));
    main.body.push(vm::Instr::simple(vm::Op::Add, 5, 4, 5));
    if (appendTrap) {
        main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 6, 0));
        main.body.push(vm::Instr::simple(vm::Op::Div, 7, 5, 6));
        main.body.push(vm::Instr{vm::Op::Ret, 7});
    } else {
        main.body.push(vm::Instr{vm::Op::Ret, 5});
    }
    return module;
}

void captureStdout(void *context, std::string_view bytes) {
    static_cast<std::string *>(context)->append(bytes);
}

struct InputCapture {
    std::string_view bytes;
    std::size_t position = 0;
};

auto readInputByte(void *context) -> int {
    auto &input = *static_cast<InputCapture *>(context);
    if (input.position >= input.bytes.size())
        return -1;
    return static_cast<unsigned char>(input.bytes[input.position++]);
}

void test_native_scalar_parity() {
    memory::Arena nativeArena;
    const auto nativeModule = makeScalarModule(nativeArena, false);
    vm::Vm nativeVm;
    const auto native = nativeVm.runMain(nativeModule);

    memory::Arena sandboxArena;
    const auto sandboxModule = makeScalarModule(sandboxArena, false);
    vm::Vm sandboxVm;
    const vm::SandboxOptions sandboxOptions{};
    const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &sandboxOptions);

    CHECK(native.status == sandbox.status, "native scalar dispatch and Sandbox statuses match");
    CHECK_EQ(native.exitCode, sandbox.exitCode,
             "native scalar dispatch and Sandbox exit codes match");
    CHECK_EQ(native.output, sandbox.output, "native scalar dispatch and Sandbox output matches");
    CHECK(native.status == vm::RunStatus::Ok, "native scalar dispatch completes");
    CHECK_EQ(native.exitCode, 42, "native scalar dispatch returns the arithmetic result");
}

auto makeArithmeticModule(memory::Arena &arena, vm::Op op, int64_t left, int64_t right)
    -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 3;
    for (int i = 0; i < 3; ++i)
        main.regTypes.push(vm::ValueType::I64);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 0, static_cast<uint16_t>(left)));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 1, static_cast<uint16_t>(right)));
    main.body.push(vm::Instr::simple(op, 2, 0, 1));
    main.body.push(vm::Instr{vm::Op::Ret, 2});
    return module;
}

auto makeFlowModule(memory::Arena &arena, vm::Op op, bool condition, bool invalidTarget = false)
    -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 2;
    main.regTypes.push(vm::ValueType::I32);
    main.regTypes.push(vm::ValueType::I32);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 0, condition ? 1 : 0));
    if (invalidTarget) {
        main.body.push(vm::Instr{op, 0, 0, 0, 9, 9});
        main.body.push(vm::Instr{vm::Op::Ret, 0});
        return module;
    }
    if (op == vm::Op::Branch)
        main.body.push(vm::Instr{op, 0, 0, 0, 4});
    else if (op == vm::Op::Branch2)
        main.body.push(vm::Instr{op, 0, 0, 0, 4, 2});
    else
        main.body.push(vm::Instr{op, 0, 0, 0, 4});
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 11));
    main.body.push(vm::Instr{vm::Op::Jump, 0, 0, 0, 5});
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 77));
    main.body.push(vm::Instr{vm::Op::Ret, 1});
    return module;
}

auto makeMemoryRoundTripModule(memory::Arena &arena, vm::Op allocationOp, bool byteAccess)
    -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 6;
    for (int i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I64);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 1, 16));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 2, 8));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 3, 0x1234));
    main.body.push(vm::Instr::simple(allocationOp, 0, 1, 2));
    if (byteAccess) {
        main.body.push(vm::Instr{vm::Op::FieldPtr, 5, 0, 0, 8});
        main.body.push(vm::Instr::simple(vm::Op::StoreI8, 5, 3));
        main.body.push(vm::Instr::simple(vm::Op::LoadI8, 4, 5));
    } else {
        main.body.push(vm::Instr::simple(vm::Op::StoreI64, 0, 3));
        main.body.push(vm::Instr::simple(vm::Op::LoadI64, 4, 0));
    }
    main.body.push(vm::Instr{vm::Op::Ret, 4});
    return module;
}

auto makeStringMemoryModule(memory::Arena &arena) -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 5;
    for (int i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I64);
    module.strings.push("ABC");
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 1, 3));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 2, 8));
    main.body.push(vm::Instr::simple(vm::Op::AllocBytes, 0, 2, 2));
    main.body.push(vm::Instr{vm::Op::StoreBytes, 0, 0, 0, 0});
    main.body.push(vm::Instr::simple(vm::Op::LoadBytes, 4, 0, 1));
    main.body.push(vm::Instr{vm::Op::Ret, 4});
    return module;
}

auto makeMemCopyModule(memory::Arena &arena) -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 7;
    for (int i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I64);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 2, 8));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 3, 8));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 5, 0x4567));
    main.body.push(vm::Instr::simple(vm::Op::MallocBytes, 0, 2, 3));
    main.body.push(vm::Instr::simple(vm::Op::AllocBytes, 4, 2, 3));
    main.body.push(vm::Instr::simple(vm::Op::StoreI64, 0, 5));
    main.body.push(vm::Instr::simple(vm::Op::MemCopy, 4, 0, 2));
    main.body.push(vm::Instr::simple(vm::Op::LoadI64, 6, 4));
    main.body.push(vm::Instr{vm::Op::Ret, 6});
    return module;
}

auto makeIndexSliceModule(memory::Arena &arena, bool outOfBounds, bool sliceLength) -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 9;
    for (int i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I64);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 1, 16));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 2, 8));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 3, 99));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 4, outOfBounds ? 1 : 0));
    main.body.push(vm::Instr::simple(vm::Op::AllocBytes, 0, 1, 2));
    main.body.push(vm::Instr::simple(vm::Op::StoreI64, 0, 3));
    if (sliceLength) {
        main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 2, 1));
        main.body.push(vm::Instr::simple(vm::Op::MakeSlice, 5, 0, 2));
        main.body.push(vm::Instr::simple(vm::Op::SlicePtr, 7, 5));
        main.body.push(vm::Instr::simple(vm::Op::SliceLen, 8, 5));
        main.body.push(vm::Instr{vm::Op::Ret, 8});
    } else {
        main.body.push(vm::Instr{vm::Op::IndexLoad, 5, 0, 4, 8, 1, 0});
        main.body.push(vm::Instr{vm::Op::Ret, 5});
    }
    return module;
}

auto makeInvalidAddressModule(memory::Arena &arena) -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 2;
    main.regTypes.push(vm::ValueType::I64);
    main.regTypes.push(vm::ValueType::I64);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 0, 0xffff));
    main.body.push(vm::Instr::simple(vm::Op::LoadI64, 1, 0));
    main.body.push(vm::Instr{vm::Op::Ret, 1});
    return module;
}

auto makeNestedCallModule(memory::Arena &arena) -> vm::Module {
    vm::Module module(arena);
    auto &main        = module.functions.emplace(arena);
    auto &middle      = module.functions.emplace(arena);
    auto &leaf        = module.functions.emplace(arena);
    main.name         = "main";
    main.returnType   = vm::ValueType::I32;
    main.regCount     = 3;
    middle.name       = "middle";
    middle.paramCount = 2;
    middle.returnType = vm::ValueType::I32;
    middle.regCount   = 3;
    leaf.name         = "leaf";
    leaf.paramCount   = 2;
    leaf.returnType   = vm::ValueType::I32;
    leaf.regCount     = 3;
    for (auto *fn : {&main, &middle, &leaf})
        for (int i = 0; i < fn->regCount; ++i)
            fn->regTypes.push(vm::ValueType::I32);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 0, 20));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 22));
    main.body.push(vm::Instr{vm::Op::CallFn, 2, 0, 1, 1});
    main.body.push(vm::Instr{vm::Op::Ret, 2});
    middle.body.push(vm::Instr{vm::Op::CallFn, 2, 0, 1, 2});
    middle.body.push(vm::Instr{vm::Op::Ret, 2});
    leaf.body.push(vm::Instr::simple(vm::Op::Add, 2, 0, 1));
    leaf.body.push(vm::Instr{vm::Op::Ret, 2});
    return module;
}

auto makeSliceCallModule(memory::Arena &arena) -> vm::Module {
    vm::Module module(arena);
    auto &main              = module.functions.emplace(arena);
    auto &sliceMaker        = module.functions.emplace(arena);
    main.name               = "main";
    main.returnType         = vm::ValueType::I32;
    main.regCount           = 5;
    sliceMaker.name         = "make_slice";
    sliceMaker.paramCount   = 2;
    sliceMaker.returnType   = vm::ValueType::Slice;
    sliceMaker.returnsSlice = true;
    sliceMaker.regCount     = 2;
    for (auto *fn : {&main, &sliceMaker})
        for (int i = 0; i < fn->regCount; ++i)
            fn->regTypes.push(vm::ValueType::I64);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 0, 12));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 7));
    main.body.push(vm::Instr{vm::Op::CallFn, 2, 0, 1, 1});
    main.body.push(vm::Instr::simple(vm::Op::SliceLen, 4, 2));
    main.body.push(vm::Instr{vm::Op::Ret, 4});
    sliceMaker.body.push(vm::Instr{vm::Op::Ret, 0});
    return module;
}

auto makeRecursiveCallModule(memory::Arena &arena, uint16_t depth) -> vm::Module {
    vm::Module module(arena);
    auto &main           = module.functions.emplace(arena);
    auto &recursive      = module.functions.emplace(arena);
    main.name            = "main";
    main.returnType      = vm::ValueType::I32;
    main.regCount        = 2;
    recursive.name       = "countdown";
    recursive.paramCount = 1;
    recursive.returnType = vm::ValueType::I32;
    recursive.regCount   = 5;
    for (auto *fn : {&main, &recursive})
        for (int i = 0; i < fn->regCount; ++i)
            fn->regTypes.push(vm::ValueType::I32);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 0, depth));
    main.body.push(vm::Instr{vm::Op::CallFn, 1, 0, 0, 1});
    main.body.push(vm::Instr{vm::Op::Ret, 1});
    recursive.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 0));
    recursive.body.push(vm::Instr::simple(vm::Op::Eq, 2, 0, 1));
    recursive.body.push(vm::Instr{vm::Op::Branch2, 0, 2, 0, 7, 3});
    recursive.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 1));
    recursive.body.push(vm::Instr::simple(vm::Op::Sub, 3, 0, 1));
    recursive.body.push(vm::Instr{vm::Op::CallFn, 4, 3, 0, 1});
    recursive.body.push(vm::Instr::simple(vm::Op::Add, 4, 4, 1));
    recursive.body.push(vm::Instr{vm::Op::Ret, 4});
    return module;
}

auto makeScalarExternModule(memory::Arena &arena, vm::Op op, std::string_view externName)
    -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 4;
    for (int i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I64);
    module.externs.push(externName);
    module.strings.push("native-call");
    if (op == vm::Op::CallExtern) {
        main.body.push(vm::Instr{vm::Op::LoadString, 0, 0, 0, 0});
        main.body.push(vm::Instr::callExtern(op, 1, 0, 0, 0));
        main.body.push(vm::Instr{vm::Op::Ret, 1});
    } else {
        main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 0, 0));
        main.body.push(vm::Instr{vm::Op::LoadString, 1, 0, 0, 0});
        main.body.push(vm::Instr::callExtern(vm::Op::CallExternRef, 2, 0, 1, 0));
        main.body.push(vm::Instr{vm::Op::Ret, 2});
    }
    return module;
}

auto makeGetcharModule(memory::Arena &arena) -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 2;
    main.regTypes.push(vm::ValueType::I64);
    main.regTypes.push(vm::ValueType::I64);
    module.externs.push("getchar");
    main.body.push(vm::Instr::callExtern(vm::Op::CallExtern, 1, 0, 0, 0));
    main.body.push(vm::Instr{vm::Op::Ret, 1});
    return module;
}

auto makePrintfModule(memory::Arena &arena) -> vm::Module {
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 4;
    for (int i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I64);
    module.externs.push("printf");
    module.strings.push("v=%d");
    main.body.push(vm::Instr{vm::Op::LoadString, 0, 0, 0, 0});
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI64, 1, 42));
    main.body.push(vm::Instr::callExternRange(3, 0, 2, 0));
    main.body.push(vm::Instr{vm::Op::Ret, 3});
    return module;
}

auto makeTransitionModule(memory::Arena &arena, std::size_t transitions) -> vm::Module {
    // Build one explicit instruction stream, then give that exact stream to
    // both the switch runner and the Zith-state runner in the benchmark below.
    std::vector<vm::Instr> instructionStream;
    instructionStream.reserve(transitions + 3U);
    instructionStream.push_back(vm::Instr::withImm(vm::Op::LoadConstI32, 0, 1));
    instructionStream.push_back(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 0));
    for (std::size_t i = 0; i < transitions; ++i)
        instructionStream.push_back(vm::Instr::simple(vm::Op::Add, 1, 1, 0));
    instructionStream.push_back(vm::Instr{vm::Op::Ret, 1});

    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.paramCount = 0;
    main.returnType = vm::ValueType::I32;
    main.regCount   = 2;
    main.regTypes.push(vm::ValueType::I32);
    main.regTypes.push(vm::ValueType::I32);
    for (const auto &instruction : instructionStream)
        main.body.push(instruction);
    return module;
}

template <typename Factory>
void checkNativeSandboxMemoryParity(Factory factory, vm::RunStatus expectedStatus,
                                    int64_t expectedCode, const char *description) {
    memory::Arena nativeArena;
    const auto nativeModule = factory(nativeArena);
    vm::Vm nativeVm;
    const auto native = nativeVm.runMain(nativeModule);

    memory::Arena sandboxArena;
    const auto sandboxModule = factory(sandboxArena);
    vm::Vm sandboxVm;
    const vm::SandboxOptions options{};
    const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &options);

    CHECK(native.status == expectedStatus, description);
    CHECK(native.status == sandbox.status, "native memory status matches Sandbox");
    CHECK_EQ(native.exitCode, sandbox.exitCode, "native memory value matches Sandbox");
    CHECK_EQ(native.message, sandbox.message, "native memory diagnostic matches Sandbox");
    if (expectedStatus == vm::RunStatus::Ok)
        CHECK_EQ(native.exitCode, expectedCode, "native memory opcode returns expected value");
}

void test_native_scalar_trap_parity() {
    memory::Arena nativeArena;
    const auto nativeModule = makeScalarModule(nativeArena, true);
    vm::Vm nativeVm;
    const auto native = nativeVm.runMain(nativeModule);

    memory::Arena sandboxArena;
    const auto sandboxModule = makeScalarModule(sandboxArena, true);
    vm::Vm sandboxVm;
    const vm::SandboxOptions sandboxOptions{};
    const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &sandboxOptions);

    CHECK(native.status == sandbox.status, "native scalar trap status matches Sandbox");
    CHECK_EQ(native.message, sandbox.message, "native scalar trap diagnostic matches Sandbox");
    CHECK(native.status == vm::RunStatus::Trap, "division by zero traps after the state slice");
}

void test_native_call_extern_io_parity() {
    {
        memory::Arena nativeArena;
        const auto nativeModule = makeNestedCallModule(nativeArena);
        vm::Vm nativeVm;
        const auto native = nativeVm.runMain(nativeModule);
        memory::Arena sandboxArena;
        const auto sandboxModule = makeNestedCallModule(sandboxArena);
        vm::Vm sandboxVm;
        const vm::SandboxOptions options{};
        const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &options);
        CHECK(native.status == sandbox.status, "nested CallFn status matches Sandbox");
        CHECK_EQ(native.exitCode, sandbox.exitCode, "nested CallFn result matches Sandbox");
        CHECK_EQ(native.exitCode, 42, "nested CallFn returns leaf result");
    }
    {
        memory::Arena nativeArena;
        const auto nativeModule = makeSliceCallModule(nativeArena);
        vm::Vm nativeVm;
        const auto native = nativeVm.runMain(nativeModule);
        memory::Arena sandboxArena;
        const auto sandboxModule = makeSliceCallModule(sandboxArena);
        vm::Vm sandboxVm;
        const vm::SandboxOptions options{};
        const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &options);
        CHECK(native.status == sandbox.status, "slice-returning CallFn status matches Sandbox");
        CHECK_EQ(native.exitCode, sandbox.exitCode, "CallFn auxiliary return matches Sandbox");
        CHECK_EQ(native.exitCode, 7, "CallFn preserves returned slice length");
    }
    {
        constexpr uint16_t depth = 30;
        memory::Arena nativeArena;
        const auto nativeModule = makeRecursiveCallModule(nativeArena, depth);
        vm::Vm nativeVm;
        const auto native = nativeVm.runMain(nativeModule);
        memory::Arena sandboxArena;
        const auto sandboxModule = makeRecursiveCallModule(sandboxArena, depth);
        vm::Vm sandboxVm;
        const vm::SandboxOptions options{};
        const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &options);
        CHECK(native.status == sandbox.status, "recursive CallFn status matches Sandbox");
        CHECK_EQ(native.exitCode, sandbox.exitCode, "recursive CallFn result matches Sandbox");
        CHECK_EQ(native.exitCode, depth, "recursive CallFn returns the countdown value");
    }
    for (const auto op : {vm::Op::CallExtern, vm::Op::CallExternRef}) {
        memory::Arena nativeArena;
        const auto nativeModule = makeScalarExternModule(nativeArena, op, "puts");
        vm::Vm nativeVm;
        std::string nativeCallbackOutput;
        const vm::IoCallbacks nativeIo{&nativeCallbackOutput, nullptr, captureStdout};
        const auto native = nativeVm.runMain(nativeModule, nativeIo);

        memory::Arena sandboxArena;
        const auto sandboxModule = makeScalarExternModule(sandboxArena, op, "puts");
        vm::Vm sandboxVm;
        std::string sandboxCallbackOutput;
        const vm::IoCallbacks sandboxIo{&sandboxCallbackOutput, nullptr, captureStdout};
        vm::SandboxOptions options{};
        options.adapters   = vm::builtinSandboxAdapters();
        const auto sandbox = sandboxVm.runMain(sandboxModule, sandboxIo, &options);

        CHECK(native.status == sandbox.status, "scalar extern call status matches Sandbox");
        CHECK_EQ(native.exitCode, sandbox.exitCode, "scalar extern return matches Sandbox");
        CHECK_EQ(native.output, sandbox.output, "scalar extern output matches Sandbox");
        CHECK_EQ(nativeCallbackOutput, sandboxCallbackOutput,
                 "scalar extern I/O callback output matches Sandbox");
        CHECK_EQ(native.output, "native-call\n", "puts writes its string and newline");
    }
    {
        memory::Arena nativeArena;
        const auto nativeModule = makeGetcharModule(nativeArena);
        vm::Vm nativeVm;
        InputCapture nativeInput{"Q"};
        const vm::IoCallbacks nativeIo{&nativeInput, readInputByte, nullptr};
        const auto native = nativeVm.runMain(nativeModule, nativeIo);

        memory::Arena sandboxArena;
        const auto sandboxModule = makeGetcharModule(sandboxArena);
        vm::Vm sandboxVm;
        InputCapture sandboxInput{"Q"};
        const vm::IoCallbacks sandboxIo{&sandboxInput, readInputByte, nullptr};
        vm::SandboxOptions options{};
        options.adapters   = vm::builtinSandboxAdapters();
        const auto sandbox = sandboxVm.runMain(sandboxModule, sandboxIo, &options);

        CHECK(native.status == sandbox.status, "CallExtern getchar status matches Sandbox");
        CHECK_EQ(native.exitCode, sandbox.exitCode, "CallExtern getchar input matches Sandbox");
        CHECK_EQ(native.exitCode, 'Q', "CallExtern getchar reads the provided byte");
    }
    {
        memory::Arena nativeArena;
        const auto nativeModule = makePrintfModule(nativeArena);
        vm::Vm nativeVm;
        std::string nativeCallbackOutput;
        const vm::IoCallbacks nativeIo{&nativeCallbackOutput, nullptr, captureStdout};
        const auto native = nativeVm.runMain(nativeModule, nativeIo);

        memory::Arena sandboxArena;
        const auto sandboxModule = makePrintfModule(sandboxArena);
        vm::Vm sandboxVm;
        std::string sandboxCallbackOutput;
        const vm::IoCallbacks sandboxIo{&sandboxCallbackOutput, nullptr, captureStdout};
        vm::SandboxOptions options{};
        options.adapters   = vm::builtinSandboxAdapters();
        const auto sandbox = sandboxVm.runMain(sandboxModule, sandboxIo, &options);

        CHECK(native.status == sandbox.status, "CallExternRange printf status matches Sandbox");
        CHECK_EQ(native.exitCode, sandbox.exitCode,
                 "CallExternRange printf length matches Sandbox");
        CHECK_EQ(native.output, sandbox.output, "CallExternRange printf output matches Sandbox");
        CHECK_EQ(nativeCallbackOutput, sandboxCallbackOutput,
                 "CallExternRange I/O callback output matches Sandbox");
        CHECK_EQ(native.output, "v=42", "CallExternRange formats and writes output");
    }
    {
        memory::Arena arena;
        const auto module = makeScalarExternModule(arena, vm::Op::CallExtern, "missing_native");
        vm::Vm nativeVm;
        const auto native = nativeVm.runMain(module);
        CHECK(native.status == vm::RunStatus::Trap, "unsupported native extern traps");
        CHECK(native.message.find("unsupported extern") != std::string::npos,
              "unsupported native extern reports its name");
        vm::SandboxOptions options{};
        vm::Vm sandboxVm;
        const auto sandbox = sandboxVm.runMain(module, {}, &options);
        CHECK(sandbox.status == vm::RunStatus::SandboxViolation,
              "Sandbox still rejects externs without an adapter");
    }
}

void test_native_memory_opcode_parity() {
    checkNativeSandboxMemoryParity(
        [](memory::Arena &arena) {
            return makeMemoryRoundTripModule(arena, vm::Op::AllocBytes, false);
        },
        vm::RunStatus::Ok, 0x1234, "native AllocBytes and I64 store/load succeed");
    checkNativeSandboxMemoryParity(
        [](memory::Arena &arena) {
            return makeMemoryRoundTripModule(arena, vm::Op::MallocBytes, true);
        },
        vm::RunStatus::Ok, 0x34, "native MallocBytes and I8/FieldPtr succeed");
    checkNativeSandboxMemoryParity(
        [](memory::Arena &arena) { return makeStringMemoryModule(arena); }, vm::RunStatus::Ok,
        0x414243, "native StoreBytes and LoadBytes preserve contents");
    checkNativeSandboxMemoryParity([](memory::Arena &arena) { return makeMemCopyModule(arena); },
                                   vm::RunStatus::Ok, 0x4567,
                                   "native MemCopy copies allocated bytes");
    checkNativeSandboxMemoryParity(
        [](memory::Arena &arena) { return makeIndexSliceModule(arena, false, false); },
        vm::RunStatus::Ok, 99, "native IndexLoad reads an in-bounds element");
    checkNativeSandboxMemoryParity(
        [](memory::Arena &arena) { return makeIndexSliceModule(arena, false, true); },
        vm::RunStatus::Ok, 1, "native MakeSlice/SlicePtr/SliceLen preserve slice fields");
    checkNativeSandboxMemoryParity(
        [](memory::Arena &arena) { return makeInvalidAddressModule(arena); }, vm::RunStatus::Trap,
        0, "native out-of-range memory access traps");
    checkNativeSandboxMemoryParity(
        [](memory::Arena &arena) { return makeIndexSliceModule(arena, true, false); },
        vm::RunStatus::Trap, 0, "native IndexLoad bounds violation traps");
}

void test_native_control_flow_parity() {
    const struct {
        vm::Op op;
        bool condition;
        int expected;
    } cases[] = {
        {vm::Op::Branch, false, 11}, {vm::Op::Branch, true, 77}, {vm::Op::Branch2, false, 11},
        {vm::Op::Branch2, true, 77}, {vm::Op::Jump, false, 77},
    };
    for (const auto &[op, condition, expected] : cases) {
        memory::Arena nativeArena;
        const auto nativeModule = makeFlowModule(nativeArena, op, condition);
        vm::Vm nativeVm;
        const auto native = nativeVm.runMain(nativeModule);

        memory::Arena sandboxArena;
        const auto sandboxModule = makeFlowModule(sandboxArena, op, condition);
        vm::Vm sandboxVm;
        const vm::SandboxOptions options{};
        const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &options);

        CHECK(native.status == sandbox.status, "native branch status matches Sandbox");
        CHECK_EQ(native.exitCode, sandbox.exitCode, "native branch result matches Sandbox");
        CHECK_EQ(native.exitCode, expected, "native branch selects the expected target");
    }

    for (const auto op : {vm::Op::Branch, vm::Op::Branch2, vm::Op::Jump}) {
        memory::Arena nativeArena;
        const auto nativeModule = makeFlowModule(nativeArena, op, true, true);
        vm::Vm nativeVm;
        const auto native = nativeVm.runMain(nativeModule);

        memory::Arena sandboxArena;
        const auto sandboxModule = makeFlowModule(sandboxArena, op, true, true);
        vm::Vm sandboxVm;
        const vm::SandboxOptions options{};
        const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &options);

        CHECK(native.status == vm::RunStatus::Trap, "native invalid branch target traps");
        CHECK(native.status == sandbox.status, "native invalid branch target matches Sandbox");
        CHECK_EQ(native.message, sandbox.message, "invalid branch diagnostics match Sandbox");
    }
}

void test_native_arithmetic_opcode_parity() {
    struct Case {
        vm::Op op;
        int expected;
    };
    const Case cases[] = {
        {vm::Op::Mul, 36},   {vm::Op::Div, 4},     {vm::Op::Rem, 0},      {vm::Op::BitAnd, 0},
        {vm::Op::BitOr, 15}, {vm::Op::BitXor, 15}, {vm::Op::Shl, 96},     {vm::Op::Shr, 1},
        {vm::Op::Neg, -12},  {vm::Op::Not, 0},     {vm::Op::BitNot, -13}, {vm::Op::Eq, 0},
        {vm::Op::Ne, 1},     {vm::Op::Lt, 0},      {vm::Op::Le, 0},       {vm::Op::Gt, 1},
        {vm::Op::Ge, 1},
    };
    for (const auto &[op, expected] : cases) {
        memory::Arena nativeArena;
        const auto nativeModule = makeArithmeticModule(nativeArena, op, 12, 3);
        vm::Vm nativeVm;
        const auto native = nativeVm.runMain(nativeModule);

        memory::Arena sandboxArena;
        const auto sandboxModule = makeArithmeticModule(sandboxArena, op, 12, 3);
        vm::Vm sandboxVm;
        const vm::SandboxOptions options{};
        const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &options);

        CHECK(native.status == sandbox.status, "native arithmetic status matches Sandbox");
        CHECK_EQ(native.exitCode, sandbox.exitCode, "native arithmetic result matches Sandbox");
        CHECK_EQ(native.exitCode, expected, "native arithmetic opcode returns expected result");
    }

    memory::Arena nativeArena;
    const auto nativeModule = makeArithmeticModule(nativeArena, vm::Op::Div, 12, 0);
    vm::Vm nativeVm;
    const auto native = nativeVm.runMain(nativeModule);
    memory::Arena sandboxArena;
    const auto sandboxModule = makeArithmeticModule(sandboxArena, vm::Op::Div, 12, 0);
    vm::Vm sandboxVm;
    const vm::SandboxOptions options{};
    const auto sandbox = sandboxVm.runMain(sandboxModule, {}, &options);
    CHECK(native.status == vm::RunStatus::Trap, "native integer division by zero traps");
    CHECK(native.status == sandbox.status, "native division-by-zero trap matches Sandbox");
    CHECK_EQ(native.message, sandbox.message, "native division-by-zero diagnostic matches Sandbox");
}

void test_native_vm_dispatch_guard_slot_and_return() {
    memory::Arena arena;
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 1;
    main.regTypes.push(vm::ValueType::I32);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 0, 42));
    main.body.push(vm::Instr{vm::Op::Ret, 0});

    CHECK_EQ(main.body.size(), 2U, "the guard slot is not part of the executable body");
    CHECK(main.body.hasValidTrailingSlot(), "each function body reserves a valid guard slot");
    CHECK(main.body[main.body.size()].op == vm::Op::Trap,
          "the guard slot contains a non-executable trap opcode");

    vm::Vm machine;
    const auto result = machine.runMain(module);
    CHECK(result.status == vm::RunStatus::Ok, "Ret reads past the final instruction safely");
    CHECK_EQ(result.exitCode, 42, "the guard slot is not executed after Ret");

    main.body[main.body.size()].op = vm::Op::Add;
    CHECK(!main.body.hasValidTrailingSlot(), "a corrupted trailing slot fails validation");
    vm::Vm invalidMachine;
    const auto invalid = invalidMachine.runMain(module);
    CHECK(invalid.status == vm::RunStatus::Trap,
          "load validation rejects a function with a corrupted trailing slot");
}

void test_native_vm_dispatch_guard_slot_after_final_instruction() {
    memory::Arena arena;
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 1;
    main.regTypes.push(vm::ValueType::I32);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 0, 42));

    vm::Vm machine;
    const auto result = machine.runMain(module);
    CHECK(result.status == vm::RunStatus::Trap,
          "falling off the executable body keeps its existing trap behavior");
    CHECK(result.message.find("at instruction 0") != std::string::npos,
          "the trailing guard opcode is readable but is not executed");
}

void test_native_vm_dispatch_error_reads_final_slot() {
    memory::Arena arena;
    vm::Module module(arena);
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 3;
    for (uint16_t i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I32);
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 0, 1));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 0));
    main.body.push(vm::Instr::simple(vm::Op::Div, 2, 0, 1));

    vm::Vm machine;
    const auto result = machine.runMain(module);
    CHECK(result.status == vm::RunStatus::Trap, "a final failing state preserves trap behavior");
    CHECK(result.message.find("at instruction 2") != std::string::npos,
          "a final error reads the trailing slot without executing it");
}

void test_native_vm_dispatch_error_stops_before_next_instruction() {
    memory::Arena arena;
    vm::Module module(arena);
    module.strings.push("must-not-print");
    module.externs.push("puts");
    auto &main      = module.functions.emplace(arena);
    main.name       = "main";
    main.returnType = vm::ValueType::I32;
    main.regCount   = 5;
    for (uint16_t i = 0; i < main.regCount; ++i)
        main.regTypes.push(vm::ValueType::I64);
    main.body.push(vm::Instr::withImm(vm::Op::LoadString, 0, 0));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 1, 1));
    main.body.push(vm::Instr::withImm(vm::Op::LoadConstI32, 2, 0));
    main.body.push(vm::Instr::simple(vm::Op::Div, 3, 1, 2));
    main.body.push(vm::Instr::callExtern(vm::Op::CallExtern, 4, 0, 0, 0));
    main.body.push(vm::Instr{vm::Op::Ret, 4});

    vm::Vm machine;
    const auto result = machine.runMain(module);
    CHECK(result.status == vm::RunStatus::Trap, "division by zero retains its trap status");
    CHECK_EQ(result.output, std::string(), "an error transition does not execute the next opcode");
}

void test_native_vm_long_transition_chain() {
    constexpr std::size_t transitions = 100'000;
    memory::Arena arena;
    const auto module = makeTransitionModule(arena, transitions);
    vm::Vm machine;
    const auto result = machine.runMain(module);
    CHECK(result.status == vm::RunStatus::Ok,
          "100k VM state transitions complete without stack growth failure");
    CHECK_EQ(result.exitCode, static_cast<int>(transitions),
             "100k VM state transitions preserve arithmetic result");
}

auto runOpcodeSwitch(const std::vector<uint8_t> &stream) -> int32_t {
    std::size_t pc = 0;
    int32_t value  = 0;
    for (;;) {
        const uint8_t opcode = stream[pc];
        if (opcode == 0)
            return value;
        const int32_t operand =
            static_cast<int32_t>(stream[pc + 1U]) | (static_cast<int32_t>(stream[pc + 2U]) << 8);
        switch (opcode) {
        case 1:
            value += operand;
            break;
        case 2:
            value -= operand;
            break;
        default:
            return -1;
        }
        pc += 3U;
    }
}

auto makeDirectOpcodeStream(std::size_t transitions) -> std::vector<uint8_t> {
    std::vector<uint8_t> stream;
    stream.reserve(transitions * 3U + 1U);
    for (std::size_t index = 0; index < transitions; ++index) {
        stream.push_back(index % 2U == 0U ? 1U : 2U);
        stream.push_back(0x34);
        stream.push_back(0x12);
    }
    stream.push_back(0);
    return stream;
}

void test_indexed_direct_state_opcode_stream() {
    constexpr std::size_t transitions = 100'000;
    auto stream = makeDirectOpcodeStream(transitions);
    const auto switchResult = runOpcodeSwitch(stream);
    const auto stateResult  = zith_direct_state_run(stream.data());
    CHECK_EQ(stateResult, switchResult,
             "indexed Zith state table and switch execute the same long byte opcode stream");
    CHECK_EQ(stateResult, 0,
             "indexed jump states decode operands and complete without stack growth");
}

void benchmark_indexed_direct_state_opcode_stream() {
    constexpr std::size_t transitions = 100'000;
    constexpr int warmups             = 2;
    constexpr int repetitions          = 9;
    auto stream = makeDirectOpcodeStream(transitions);
    for (int i = 0; i < warmups; ++i) {
        (void)runOpcodeSwitch(stream);
        (void)zith_direct_state_run(stream.data());
    }

    auto measure = [&](auto runner) {
        std::array<long long, repetitions> samples{};
        int checksum = 0;
        for (int i = 0; i < repetitions; ++i) {
            const auto start = std::chrono::steady_clock::now();
            checksum += runner();
            samples[static_cast<std::size_t>(i)] =
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - start)
                    .count();
        }
        CHECK_EQ(checksum, 0, "direct opcode benchmark runners return matching result");
        std::sort(samples.begin(), samples.end());
        return samples[samples.size() / 2];
    };

    const auto switchNanos = measure([&] { return runOpcodeSwitch(stream); });
    const auto stateNanos  = measure([&] { return zith_direct_state_run(stream.data()); });
    std::printf(
        "indexed-opcode benchmark 9-run median (%zu instructions): switch=%lld ns, Zith-jump=%lld ns\n",
        transitions, switchNanos, stateNanos);
}

void benchmark_native_dispatch() {
    constexpr std::size_t transitions = 100'000;
    constexpr int repetitions         = 5;
    memory::Arena arena;
    const auto module = makeTransitionModule(arena, transitions);
    auto measure      = [&](bool useStateDispatch) {
        if (useStateDispatch)
            registerNativeVmDispatch();
        else
            vm::installNativeDispatchRunner(nullptr);
        std::array<long long, repetitions> samples{};
        int result = 0;
        for (int i = 0; i < repetitions; ++i) {
            vm::Vm machine;
            const auto start = std::chrono::steady_clock::now();
            const auto run   = machine.runMain(module);
            samples[static_cast<std::size_t>(i)] =
                std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - start)
                    .count();
            result += run.exitCode;
        }
        std::sort(samples.begin(), samples.end());
        CHECK_EQ(result, static_cast<int>(transitions) * repetitions,
                 "benchmark paths execute identical VM corpus");
        return samples[samples.size() / 2];
    };

    const auto switchMicros      = measure(false);
    const auto actualStateMicros = measure(true);
    std::printf(
        "native-vm benchmark 5-run median (%zu transitions): switch=%lld us, Zith-state=%lld us\n",
        transitions, static_cast<long long>(switchMicros),
        static_cast<long long>(actualStateMicros));
    registerNativeVmDispatch();
}

} // namespace

void test_native_vm_dispatch() {
    registerNativeVmDispatch();
    test_native_scalar_parity();
    test_native_scalar_trap_parity();
    test_native_call_extern_io_parity();
    test_native_memory_opcode_parity();
    test_native_control_flow_parity();
    test_native_arithmetic_opcode_parity();
    test_native_vm_dispatch_guard_slot_and_return();
    test_native_vm_dispatch_guard_slot_after_final_instruction();
    test_native_vm_dispatch_error_reads_final_slot();
    test_native_vm_dispatch_error_stops_before_next_instruction();
    test_native_vm_long_transition_chain();
    test_indexed_direct_state_opcode_stream();
    benchmark_indexed_direct_state_opcode_stream();
    benchmark_native_dispatch();
}

TEST_MAIN(native_vm_dispatch)
