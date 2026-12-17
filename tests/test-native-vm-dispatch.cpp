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

