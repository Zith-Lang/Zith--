#pragma once

#include "cache/cache-types.hpp"

#include <optional>
#include <string_view>

namespace zith::zirl {

// Outcome of decoding a zirl artifact. `Invalid` is a structural problem
// (truncation, bad magic, checksum failure). `VersionMismatch` is a
// well-formed artifact whose compiler ABI revision or container format does
// not match this build (ADR-0066 D4/I6): the caller rejects it with a
// diagnostic and rebuilds, rather than treating it as a silent miss.
enum class ReadStatus : uint8_t { Ok, Invalid, VersionMismatch };

struct ReadResult {
    ReadStatus status = ReadStatus::Invalid;
    // Filled for a VersionMismatch so the diagnostic can name the versions.
    uint32_t artifact_abi_version       = 0;
    uint32_t artifact_container_version = 0;
    std::optional<cache::Artifact> artifact;
};

// Decodes a zirl artifact.  Returns std::nullopt on any structural problem
// (truncation, bad magic, version mismatch, checksum failure).
class Reader {
public:
    [[nodiscard]] static std::optional<cache::Artifact> read(std::string_view bytes);

    // Like `read`, but distinguishes a version mismatch from a structural
    // problem so the session can emit the ADR-0066 D4 diagnostic.
    [[nodiscard]] static ReadResult readDetailed(std::string_view bytes);
};

} // namespace zith::zirl
