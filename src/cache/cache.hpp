#pragma once

#include "cache/cache-entry.hpp"
#include "cache/cache-types.hpp"
#include "cache/manifest.hpp"
#include "types/type-id.hpp"
#include "zirl/zirl-header.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace zith::cache {

struct StoreMetrics {
    size_t hits      = 0;
    size_t misses    = 0;
    size_t invalid   = 0;
    size_t writes    = 0;
    size_t evictions = 0;
};

/// Describes a persisted canonical opaque mapping that the current registry
/// cannot reproduce.  Callers use this to produce an actionable, deterministic
/// cache-evolution diagnostic instead of a generic invalidation notice.
struct CanonicalDivergence {
    types::TypeCanonicalId canonical_id;
    uint32_t persisted_tag   = 0;
    uint32_t current_tag     = 0;
    bool field_order_changed = false;
    bool registry_conflicts  = false;
    std::string recovery_command;
};

/// Formats the canonical id as `0x<16 hex hi>:<16 hex lo>`. Shared by every
/// hydration diagnostic so the failing canonical id is named identically.
[[nodiscard]] std::string formatCanonicalId(const types::TypeCanonicalId &canonical_id);

/// Builds the actionable E2010 message for a persisted canonical mapping that
/// no longer matches the project registry, naming the exact canonical id and
/// the deterministic recovery command. This is the single shared wording used
/// by both hydration validation paths.
[[nodiscard]] std::string canonicalDivergenceMessage(const CanonicalDivergence &divergence,
                                                     uint32_t persisted_tag);

struct CanonicalIdLess {
    [[nodiscard]] bool operator()(const types::TypeCanonicalId &a,
                                  const types::TypeCanonicalId &b) const noexcept {
        return a.hi != b.hi ? a.hi < b.hi : a.lo < b.lo;
    }
};

/// 64-bit FNV-1a fingerprint of a canonical id -> tag listing, hashed in
/// `(hi, lo)` order so it is independent of assignment order (ADR-0066 D5).
/// Two listings with the same mappings produce the same fingerprint; any
/// difference (an added, removed, or retagged id) produces a different one.
/// An empty listing yields 0, which is reserved for "no fingerprint recorded".
[[nodiscard]] uint64_t
canonicalListingFingerprint(const std::map<types::TypeCanonicalId, uint32_t, CanonicalIdLess> &listing);

/// Builds the actionable diagnostic for an artifact whose recorded tag-listing
/// fingerprint no longer matches the project registry, the trust-boundary error
/// that must never be a silent reuse with swapped tags (ADR-0066 D5).
[[nodiscard]] std::string canonicalFingerprintMismatchMessage(uint64_t registry_fingerprint,
                                                              uint64_t artifact_fingerprint);

// Persistent per-module artifact store.  Owns the on-disk cache directory and a
// Manifest for reverse-dependency invalidation.  Thread-safe.
class Store {
public:
    /// `cache_root` owns the disposable artifacts (`modules/`, the manifest).
    /// `identity_root` owns the durable `canonical-any` registry; when empty it
    /// falls back to `cache_root`, which keeps direct Store users (and tests)
    /// working while production callers pass the durable identity directory
    /// (ADR-0066 D2), outside the disposable artifact directory.
    Store(std::string cache_root, SemanticCompatibilityProfile semantic_profile,
          std::string identity_root = {});

    /// Return the project-local opaque tag for `canonical_id`, assigning a new
    /// stable tag when the id is seen for the first time and persisting it to
    /// the durable registry (`canonical-any`).
    uint32_t assignCanonicalId(const types::TypeCanonicalId &canonical_id);

    /// Deterministic batch assignment (ADR-0066 D2/D3). Every requested id is
    /// resolved in a single pass: ids already in the durable registry keep their
    /// tag, and genuinely new ids are sorted by `(hi, lo)` and appended after the
    /// current maximum tag. A clean registry therefore yields the same tag for a
    /// canonical type regardless of the order in which the ids are observed (and
    /// hence of module compilation order). Returns the full id -> tag map for the
    /// requested ids, which is empty when any id could not be assigned.
    [[nodiscard]] std::map<types::TypeCanonicalId, uint32_t, CanonicalIdLess>
    assignCanonicalIds(const std::vector<types::TypeCanonicalId> &canonical_ids);

    /// Returns the currently assigned canonical tag, without assigning a new
    /// id when the canonical is not present.  Used by hydration checks.
    [[nodiscard]] std::optional<uint32_t>
    lookupCanonicalId(const types::TypeCanonicalId &canonical_id) const;

    /// Checks whether a persisted mapping still matches the project registry.
    /// When it does not, the divergence carries the current/persisted ids so a
    /// hydration diagnostic can identify the exact canonical type.
    [[nodiscard]] CanonicalDivergence
    checkCanonicalMapping(const types::TypeCanonicalId &canonical_id, uint32_t persisted_tag) const;

    // Try to load and validate the artifact for `canonical_path` whose source
    // fingerprint is `fp`.  Returns the artifact on a full hit, or std::nullopt
    // on any miss/invalidation/corruption.  Increments metrics accordingly.
    [[nodiscard]] std::optional<Artifact> load(const CanonicalModuleIdentity &module_identity,
                                               const ContentFingerprint &fingerprint);

    // Try to load and validate the artifact for `canonical_path` whose source
    // fingerprint is `fp`.  Returns a fully validated CacheEntry on a full hit,
    // or std::nullopt on any miss/invalidation/corruption.
    [[nodiscard]] std::optional<CacheEntry>
    loadEntry(const CanonicalModuleIdentity &module_identity,
              const ContentFingerprint &fingerprint);

    // Remove an artifact that failed validation so later loads do not repeat
    // the same parse/check work. Best-effort and reflected in metrics.
    void dropInvalid(std::string_view canonical_path);

    // Describes a well-formed artifact whose compiler ABI revision or container
    // format did not match this build (ADR-0066 D4/I6). Reported by the session
    // as a diagnostic; the module is then rebuilt. Set by the most recent
    // load/loadEntry, and cleared when that load does not hit a version mismatch.
    struct AbiMismatch {
        bool present                      = false;
        uint32_t artifact_abi_version     = 0;
        uint32_t artifact_container_version = 0;
    };
    [[nodiscard]] AbiMismatch lastAbiMismatch() const;

    // Persist `artifact` to disk and update the manifest.  Best-effort: disk
    // write failures are swallowed and only reflected in metrics.
    void store(const Artifact &artifact);

    // Invalidate a module and all of its transitive dependents.
    void invalidate(std::string_view canonical_path);

    [[nodiscard]] StoreMetrics metrics() const;
    [[nodiscard]] std::optional<ManifestEntry> manifestEntry(std::string_view canonical_path) const;

    [[nodiscard]] const std::string &root() const noexcept {
        return cache_root_;
    }

    /// Durable identity directory that owns the `canonical-any` registry.
    [[nodiscard]] const std::string &identityRoot() const noexcept {
        return identity_root_;
    }

    /// 64-bit FNV-1a fingerprint of the current durable tag listing, hashed in
    /// `(hi, lo)` order (ADR-0066 D5). 0 when the registry is empty. This is the
    /// registry's identity; it is also persisted in the registry file.
    [[nodiscard]] uint64_t canonicalFingerprint() const;

    /// Trust-boundary check (ADR-0066 D5): compares the whole-registry tag
    /// fingerprint recorded in an exchanged artifact with the current registry
    /// fingerprint. Equality means the artifact was built against the same tag
    /// listing; a mismatch is a hard error, never a silent reuse with swapped
    /// tags. A recorded fingerprint of 0 predates D5 and is accepted.
    ///
    /// This is deliberately NOT applied to ordinary incremental hydration: the
    /// registry grows as unrelated modules add types, so a whole-registry
    /// fingerprint goes stale for a still-valid local artifact. Incremental
    /// validity stays the per-mapping consistency check; equality applies only
    /// when an artifact crosses a build/person boundary.
    [[nodiscard]] bool checkCanonicalFingerprint(uint64_t artifact_fingerprint) const;

private:
    std::string cache_root_;
    std::string identity_root_;
    SemanticCompatibilityProfile semantic_profile_;
    Manifest manifest_;
    mutable std::mutex canonical_mutex_;
    std::map<types::TypeCanonicalId, uint32_t, CanonicalIdLess> canonical_registry_;
    std::map<uint32_t, types::TypeCanonicalId> canonical_by_tag_;
    // Fingerprint recorded in the registry file, validated against the
    // recomputed listing on load and refreshed on every save (D5).
    uint64_t stored_fingerprint_ = 0;
    // Most recent version-mismatch observation (ADR-0066 D4/I6).
    AbiMismatch last_abi_mismatch_;
    mutable std::mutex metrics_mutex_;
    StoreMetrics metrics_;

    [[nodiscard]] std::string artifactPath(std::string_view canonical_path) const;
    [[nodiscard]] std::string canonicalRegistryPath() const;
    void loadCanonicalRegistry();
    void saveCanonicalRegistryLocked();
    void bumpHits() {
        std::lock_guard<std::mutex> lock(metrics_mutex_);
        ++metrics_.hits;
    }
    void bumpMisses() {
        std::lock_guard<std::mutex> lock(metrics_mutex_);
        ++metrics_.misses;
    }
    void bumpInvalid() {
        std::lock_guard<std::mutex> lock(metrics_mutex_);
        ++metrics_.invalid;
    }
    void bumpWrites() {
        std::lock_guard<std::mutex> lock(metrics_mutex_);
        ++metrics_.writes;
    }
};

} // namespace zith::cache
