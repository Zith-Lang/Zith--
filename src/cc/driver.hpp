#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace zith::cc {

enum class CCompileBackend : uint8_t { None, ExternalCc, LibTcc };
enum class LinkBackend : uint8_t { None, LldApi, ExternalCc, WasmLd };

enum class DiagnosticKind : uint8_t {
    TccUnavailable,
    TccUnsupportedTriple,
    LldUnavailable,
    CCompileDisabled,
    CCompilationFailed,
    LinkFailed,
    MissingSourceRoot,
    SourceDiscoveryFailed,
    InvalidLibraryName,
};

struct Diagnostic {
    DiagnosticKind kind = DiagnosticKind::SourceDiscoveryFailed;
    std::string message;
    std::string path;
};

struct DiscoveryResult {
    bool ok = true;
    std::vector<std::string> sourcePaths;
    std::vector<Diagnostic> diagnostics;
};

struct CCompileRequest {
    std::string inputPath;
    std::string outputPath;
    std::string targetTriple;
    std::string sysroot;
    std::string driverOverride;
    std::vector<std::string> includeDirs;
    std::vector<std::string> defines;
    bool verbose = false;
};

struct CCompileResult {
    bool ok                 = false;
    CCompileBackend backend = CCompileBackend::None;
    std::string commandDisplay;
    std::string toolOutput;
    std::vector<Diagnostic> diagnostics;
};

struct LinkRequest {
    std::string outputPath;
    std::string targetTriple;
    std::string sysroot;
    std::string driverOverride;
    std::string primaryObjectPath;
    std::vector<std::string> extraObjectPaths;
    std::vector<std::string> libraryDirs;
    std::vector<std::string> libraries;
    bool verbose = false;
};

struct LinkResult {
    bool ok             = false;
    LinkBackend backend = LinkBackend::None;
    std::string commandDisplay;
    std::string toolOutput;
    std::vector<Diagnostic> diagnostics;
};

/// Recursively discovers `*.c` sources under `roots`. Directories under any of
/// `excludedRoots` are compiler-owned artifact trees (for example the project
/// `cache/`) and are never scanned, so generated C ABI adapters are not
/// recompiled as project sources.
DiscoveryResult discoverCSources(const std::vector<std::string> &roots,
                                 const std::vector<std::string> &excludedRoots = {});
CCompileResult compileCSource(const CCompileRequest &request);
LinkResult linkNative(const LinkRequest &request);
bool isValidLibraryName(std::string_view name);
/// Whether an explicit target triple matches the host's architecture and ABI.
bool isHostCompatibleTriple(std::string_view targetTriple);
std::string displayCommand(const std::vector<std::string> &arguments);

/// Run `arguments` as a child process, capturing merged stdout/stderr into
/// `output`, and return its raw wait status (or -1 on spawn failure). When
/// `limitTestLogs` is set, framed test-log bodies in the captured output are
/// bounded through common::TestOutputBuffer instead of appended verbatim.
int captureProgram(const std::vector<std::string> &arguments, std::string &output,
                   bool limitTestLogs = false);

} // namespace zith::cc
