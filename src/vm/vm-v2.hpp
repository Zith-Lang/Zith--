#pragma once

#include "vm/typed-ir.hpp"
#include "vm/vm-memory.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace zith::vm {

enum class RunStatus : uint8_t {
    Ok,
    MissingMain,
    Trap,
    Unsupported,
    Oom,
    Cancelled,
    SandboxViolation,
};

struct SandboxAdapterAccess {
    using ReadGuest     = auto (*)(void *, std::size_t, std::span<std::uint8_t>) -> bool;
    using WriteGuest    = auto (*)(void *, std::size_t, std::span<const std::uint8_t>) -> bool;
    using WriteOutput   = auto (*)(void *, std::string_view) -> bool;
    using ReadInputByte = auto (*)(void *) -> int;

    void *context               = nullptr;
    ReadGuest readGuest         = nullptr;
    WriteGuest writeGuest       = nullptr;
    WriteOutput writeOutput     = nullptr;
    ReadInputByte readInputByte = nullptr;
};

struct ExternAdapter {
    using Invoke = auto (*)(SandboxAdapterAccess &, std::string_view, std::span<const std::int64_t>,
                            std::int64_t &) -> bool;
    std::string_view name;
    Invoke invoke = nullptr; // null selects the VM-local implementation for this name.
};

struct SandboxOptions {
    std::uint64_t maxInstructions = 1'000'000;
    std::size_t maxOutputBytes    = 64U * 1024U;
    std::chrono::milliseconds timeout{2'000};
    std::span<const ExternAdapter> adapters{};
};

[[nodiscard]] auto builtinSandboxAdapters() noexcept -> std::span<const ExternAdapter>;

using NativeDispatchRunner = auto (*)(void *, int32_t) -> int32_t;
void installNativeDispatchRunner(NativeDispatchRunner runner) noexcept;
extern "C" int32_t zith_vm_execute_simple(void *context, int32_t expectedOpcode);

struct IoCallbacks {
    using ReadByte   = auto (*)(void *) -> int;
    using WriteBytes = auto (*)(void *, std::string_view) -> void;

    void *context          = nullptr;
    ReadByte readByte      = nullptr;
    WriteBytes writeStdout = nullptr;
};

struct RunResult {
    RunStatus status = RunStatus::Ok;
    int64_t exitCode = 0;
    std::string message;
    std::string output;
};

class Vm {
public:
    explicit Vm(std::size_t linearMemoryCapacity = 1U << 20);

    auto runMain(const Module &module, IoCallbacks io = {}, const SandboxOptions *sandbox = nullptr)
        -> RunResult;

    [[nodiscard]] auto memory() const noexcept -> const LinearMemory & {
        return memory_;
    }

private:
    LinearMemory memory_;
};

} // namespace zith::vm
