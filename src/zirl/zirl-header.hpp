#pragma once

#include <cstdint>
#include <string_view>

namespace zith::zirl {

// Zith Intermediate Representation on disk (zirl).
//
// One artifact per canonical module path.  Layout:
//
//   [fixed header]
//   [identity strings]
//   [dependency records]
//   [section table]
//   section payloads
//
// Container and HIR versions evolve independently. Section IDs and flags make
// optional metadata skippable without weakening required HIR validation.

inline constexpr uint32_t kMagic = 0x5A49524Cu; // "ZIRL"
// Version 20 introduced the canonical HIR compatibility header.
// Version 22 stores binding alignment on each alloca expression.
// Version 23 adds the canonical tag-listing fingerprint to the fixed header.
// Version 24 stores generic-instantiation identity as structured canonical ids
// (ADR-0066 I5) instead of recovering it from the emitted symbol text.
// Version 25 adds the compiler ABI revision to the fixed header (ADR-0066 I6).
inline constexpr uint32_t kContainerVersion = 25;
// Compiler ABI revision (ADR-0066 D4): bumped by hand when public symbols, the
// calling convention, or public layout change incompatibly. Distinct from the
// container format version (layout of the artifact) and from the per-module
// `public_abi` hash. A well-formed artifact whose value differs is rejected
// with a diagnostic and rebuilt; a hard error is reserved for the D5 trust
// boundary.
inline constexpr uint32_t kCompilerAbiVersion = 1;
inline constexpr uint8_t kEndianLittle   = 1;
inline constexpr uint16_t kSectionSchemaVersion = 1;
// Version 6 stores the empty string in the string table instead of mapping it
// to the id-0 "absent" sentinel. An empty string literal previously collided
// with the sentinel and hydrated as `strings[0]`, so version-5 artifacts must
// be rejected and rebuilt rather than read back with the wrong literal.
inline constexpr uint16_t kMetadataSectionSchemaVersion = 6;
inline constexpr uint16_t kDeclsSectionSchemaVersion = 2;
inline constexpr uint16_t kTemplatesSectionSchemaVersion = 2;
inline constexpr uint16_t kCodeSectionSchemaVersion = 3;
inline constexpr uint16_t kAttrsSectionSchemaVersion = 4;
// Version 2 replaces the string type-argument spellings with the two 64-bit
// words of each concrete canonical type id, split into owner and method lists.
inline constexpr uint16_t kInstantiationSectionSchemaVersion = 2;
inline constexpr uint16_t kSectionFlagRequired = 1;
inline constexpr uint16_t kKnownSectionFlags = kSectionFlagRequired;
// 104 bytes through container version 24, plus 4 for the compiler ABI revision
// added in version 25 (ADR-0066 I6).
inline constexpr uint16_t kFixedHeaderSize = 108;
inline constexpr uint16_t kSectionEntrySize = 24;

enum class SectionId : uint16_t {
    Header    = 0,
    Metadata  = 1, // sec2: strings, paths, identifiers, constants
    Decls     = 2, // sec3: exported/module-visible declarations
    Templates = 3, // sec4: generic blueprints
    Code      = 4, // sec5: concrete lowered HIR bodies
    Attrs     = 5, // sec6: HIR residual ownership/call/fn attributes
    Instantiations = 6, // optional summary; concrete bodies are in Code
    FrontendProvenance = 7, // optional producer identity, not an HIR compatibility key
    Debug     = 8, // optional, reserved
    Vir       = 9, // optional derived VM IR; never required to hydrate HIR
};

struct SectionEntry {
    uint16_t id = 0;
    uint16_t flags = 0;
    uint16_t schema_version = kSectionSchemaVersion;
    uint16_t reserved = 0;
    uint64_t offset = 0;
    uint64_t size   = 0;
};

struct FileHeader {
    uint32_t magic              = kMagic;
    uint32_t container_version  = kContainerVersion;
    uint32_t hir_schema_version = 0;
    uint8_t endianness          = kEndianLittle;
    uint8_t reserved             = 0;
    uint16_t section_count      = 0;
    uint32_t header_size        = 0; // bytes from file start to end of section table
    uint32_t checksum           = 0; // FNV-1a fold over identity, dependencies, and sections
    // Compiler ABI revision (ADR-0066 D4). Distinct from container_version and
    // from the per-module public_abi hash.
    uint32_t abi_version        = kCompilerAbiVersion;
    uint64_t required_features   = 0;
    uint64_t optional_features   = 0;
    uint64_t source_fp_primary   = 0;
    uint64_t source_fp_secondary = 0;
    uint32_t semantic_profile_version = 0;
    uint32_t public_abi_hi      = 0;
    uint32_t public_abi_lo      = 0;
    // FNV-1a-64 fingerprint of the canonical id -> tag listing at build time
    // (ADR-0066 D5). 0 when the artifact carried no canonical mappings.
    uint64_t canonical_fingerprint = 0;
    uint32_t dep_count          = 0;
    uint32_t decl_count         = 0;
    uint32_t template_count     = 0;
    uint32_t fn_count           = 0;
    uint32_t canonical_path_len = 0; // followed by canonical_path bytes
    uint32_t module_name_len    = 0;
    uint32_t semantic_profile_name_len = 0;
};

[[nodiscard]] uint32_t fnv1a32(std::string_view data) noexcept;
[[nodiscard]] uint32_t fnv1a32(const uint8_t *data, size_t len) noexcept;

// 64-bit FNV-1a. Used for the canonical tag-listing fingerprint (ADR-0066 D5),
// where 32 bits are too few to make accidental collisions implausible.
[[nodiscard]] uint64_t fnv1a64(std::string_view data) noexcept;
[[nodiscard]] uint64_t fnv1a64(const uint8_t *data, size_t len) noexcept;

} // namespace zith::zirl
