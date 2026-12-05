#include "cache.hpp"

#include "cache/cache-entry.hpp"
#include "memory/flat-set.hpp"
#include "zirl/zirl-header.hpp"
#include "zirl/zirl-reader.hpp"
#include "zirl/zirl-writer.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace zith::cache {

namespace fs = std::filesystem;

namespace {

// Stable hash of a canonical path used to derive a flat artifact filename.
uint32_t pathHash(std::string_view path) {
    return zith::zirl::fnv1a32(path);
}

bool parseHexU64(std::string_view text, uint64_t &out) {
    const auto *begin = text.data();
    const auto *end   = begin + text.size();
    auto [ptr, ec]    = std::from_chars(begin, end, out, 16);
    return ec == std::errc{} && ptr == end;
}

bool parseDecimalU32(std::string_view text, uint32_t &out) {
    const auto *begin = text.data();
    const auto *end   = begin + text.size();
    auto [ptr, ec]    = std::from_chars(begin, end, out, 10);
    return ec == std::errc{} && ptr == end;
}

} // namespace

Store::Store(std::string cache_root, SemanticCompatibilityProfile semantic_profile,
             std::string identity_root)
    : cache_root_(std::move(cache_root)),
      identity_root_(identity_root.empty() ? cache_root_ : std::move(identity_root)),
      semantic_profile_(std::move(semantic_profile)), manifest_(cache_root_ + "/modules") {
    std::error_code ec;
    fs::create_directories(cache_root_ + "/modules", ec);
    manifest_.load();
    loadCanonicalRegistry();
}

uint32_t Store::assignCanonicalId(const types::TypeCanonicalId &canonical_id) {
    std::lock_guard<std::mutex> lock(canonical_mutex_);
    if (const auto existing = canonical_registry_.find(canonical_id);
        existing != canonical_registry_.end())
        return existing->second;
    const uint32_t tag = static_cast<uint32_t>(canonical_registry_.size()) + 1U;
    if (tag == 0U || canonical_by_tag_.contains(tag))
        return 0U;
    canonical_registry_[canonical_id] = tag;
    canonical_by_tag_[tag]            = canonical_id;
    saveCanonicalRegistryLocked();
    return tag;
}

std::map<types::TypeCanonicalId, uint32_t, CanonicalIdLess>
Store::assignCanonicalIds(const std::vector<types::TypeCanonicalId> &canonical_ids) {
    std::lock_guard<std::mutex> lock(canonical_mutex_);

    std::map<types::TypeCanonicalId, uint32_t, CanonicalIdLess> assigned;
    // Already-known ids keep their persisted tag; only genuinely new ids are
    // appended, so adding/removing modules never renumbers an existing tag.
    std::set<types::TypeCanonicalId, CanonicalIdLess> pending;
    uint32_t next_tag = 1U;
    for (const auto &[id, tag] : canonical_registry_)
        next_tag = std::max(next_tag, tag + 1U);
    for (const auto &canonical_id : canonical_ids) {
        if (const auto existing = canonical_registry_.find(canonical_id);
            existing != canonical_registry_.end()) {
            assigned[canonical_id] = existing->second;
            continue;
        }
        pending.insert(canonical_id);
    }

    // Deterministic first assignment: sort the new canonical ids by `(hi, lo)`
    // before the sequential assignment so a clean registry produces the same
    // tags independent of the order the ids were observed (D2/D3).
    bool changed = false;
    for (const auto &canonical_id : pending) {
        const uint32_t tag = next_tag++;
        if (tag == 0U || canonical_by_tag_.contains(tag))
            return {};
        canonical_registry_[canonical_id] = tag;
        canonical_by_tag_[tag]            = canonical_id;
        assigned[canonical_id]            = tag;
        changed                           = true;
    }
    if (changed)
        saveCanonicalRegistryLocked();
    return assigned;
}

std::optional<uint32_t> Store::lookupCanonicalId(const types::TypeCanonicalId &canonical_id) const {
    std::lock_guard<std::mutex> lock(canonical_mutex_);
    const auto existing = canonical_registry_.find(canonical_id);
    if (existing == canonical_registry_.end())
        return std::nullopt;
    return existing->second;
}

CanonicalDivergence Store::checkCanonicalMapping(const types::TypeCanonicalId &canonical_id,
                                                 uint32_t persisted_tag) const {
    std::lock_guard<std::mutex> lock(canonical_mutex_);
    CanonicalDivergence divergence;
    divergence.canonical_id  = canonical_id;
    divergence.persisted_tag = persisted_tag;
    const auto current       = canonical_registry_.find(canonical_id);
    if (current != canonical_registry_.end())
        divergence.current_tag = current->second;
    const auto tag_owner           = canonical_by_tag_.find(persisted_tag);
    divergence.field_order_changed = persisted_tag != 0U && tag_owner != canonical_by_tag_.end() &&
                                     tag_owner->second != canonical_id;
    divergence.registry_conflicts =
        divergence.current_tag != 0U &&
        (divergence.current_tag != persisted_tag || divergence.field_order_changed);
    divergence.recovery_command =
        "delete " + identity_root_ + "/canonical-any and the cached .zirl artifacts, then rebuild";
    return divergence;
}

std::string formatCanonicalId(const types::TypeCanonicalId &canonical_id) {
    std::ostringstream stream;
    stream << "0x" << std::hex << std::setfill('0') << std::setw(16) << canonical_id.hi << ':'
           << std::setw(16) << canonical_id.lo;
    return stream.str();
}

std::string canonicalDivergenceMessage(const CanonicalDivergence &divergence,
                                       uint32_t persisted_tag) {
    std::ostringstream message;
    message << "cached canonical opaque tag is unstable for canonical id "
            << formatCanonicalId(divergence.canonical_id);
    if (divergence.current_tag != 0U)
        message << " (artifact " << persisted_tag << ", registry " << divergence.current_tag << ')';
    message << "; deterministic recovery: " << divergence.recovery_command;
    return message.str();
}

uint64_t canonicalListingFingerprint(
    const std::map<types::TypeCanonicalId, uint32_t, CanonicalIdLess> &listing) {
    if (listing.empty())
        return 0;
    // Serialize the (hi, lo, tag) triples in canonical `(hi, lo)` order — the
    // map already iterates in that order — into a little-endian byte stream and
    // hash it with the shared FNV-1a-64 primitive, so the fingerprint is
    // independent of the order the ids were assigned (D5).
    std::vector<uint8_t> bytes;
    bytes.reserve(listing.size() * 20U);
    const auto append = [&bytes](uint64_t word) {
        for (uint32_t i = 0; i < 8; ++i)
            bytes.push_back(static_cast<uint8_t>((word >> (8U * i)) & 0xFFU));
    };
    for (const auto &[canonical_id, tag] : listing) {
        append(canonical_id.hi);
        append(canonical_id.lo);
        append(tag);
    }
    return zith::zirl::fnv1a64(bytes.data(), bytes.size());
}

std::string canonicalFingerprintMismatchMessage(uint64_t registry_fingerprint,
                                                uint64_t artifact_fingerprint) {
    std::ostringstream message;
    message << "exchanged artifact was built against a different canonical tag listing "
            << "(artifact fingerprint 0x" << std::hex << std::setfill('0') << std::setw(16)
            << artifact_fingerprint << ", registry fingerprint 0x" << std::setw(16)
            << registry_fingerprint << "); the artifact's opaque tags cannot be trusted — rebuild it "
            << "against this project instead of reusing it";
    return message.str();
}

std::string Store::artifactPath(std::string_view canonical_path) const {
    std::ostringstream oss;
    oss << cache_root_ << "/modules/" << std::hex << pathHash(canonical_path) << ".zirl";
    return oss.str();
}

std::string Store::canonicalRegistryPath() const {
    return identity_root_ + "/canonical-any";
}

void Store::loadCanonicalRegistry() {
    std::lock_guard<std::mutex> lock(canonical_mutex_);
    canonical_registry_.clear();
    canonical_by_tag_.clear();
    stored_fingerprint_ = 0;
    const auto path = fs::path(canonicalRegistryPath());
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return;
    std::string line;
    bool header_seen = false;
    while (std::getline(input, line)) {
        if (line.empty())
            continue;
        // Header line: `#zith-canonical-any <fingerprint-hex>`. The fingerprint
        // is the registry's recorded identity (D5); it is verified against the
        // recomputed listing below and dropped on mismatch so a tampered file
        // cannot silently keep swapped tags.
        if (line.front() == '#') {
            const auto space = line.find(' ');
            if (space != std::string::npos) {
                header_seen = true;
                (void)parseHexU64(std::string_view(line).substr(space + 1), stored_fingerprint_);
            }
            continue;
        }
        const auto first = line.find(':');
        const auto last  = line.rfind(':');
        if (first == std::string::npos || last == std::string::npos || first == last)
            continue;
        types::TypeCanonicalId canonical_id;
        uint32_t tag = 0;
        if (!parseHexU64(std::string_view(line).substr(0, first), canonical_id.hi) ||
            !parseHexU64(std::string_view(line).substr(first + 1, last - first - 1),
                         canonical_id.lo) ||
            !parseDecimalU32(std::string_view(line).substr(last + 1), tag) || tag == 0U)
            continue;
        if (canonical_registry_.contains(canonical_id) || canonical_by_tag_.contains(tag))
            continue;
        canonical_registry_[canonical_id] = tag;
        canonical_by_tag_[tag]            = canonical_id;
    }

    // The recorded identity must match the recomputed listing. A mismatch means
    // the durable file was edited or truncated; drop the whole registry so tags
    // are re-derived deterministically rather than trusted while wrong. A file
    // with no identity header at all predates D5 and is accepted as-is.
    if (header_seen && stored_fingerprint_ != canonicalListingFingerprint(canonical_registry_)) {
        canonical_registry_.clear();
        canonical_by_tag_.clear();
        stored_fingerprint_ = 0;
    }
}

void Store::saveCanonicalRegistryLocked() {
    std::error_code ec;
    fs::create_directories(identity_root_, ec);
    const auto path = fs::path(canonicalRegistryPath());
    const auto tmp  = fs::path(canonicalRegistryPath() + ".tmp");
    std::ofstream output(tmp, std::ios::binary | std::ios::trunc);
    if (!output)
        return;
    stored_fingerprint_ = canonicalListingFingerprint(canonical_registry_);
    // First line records the tag-listing fingerprint (D5): the registry's own
    // identity, checked at trust boundaries and verified on load.
    output << "#zith-canonical-any " << std::hex << std::nouppercase << stored_fingerprint_ << '\n';
    for (const auto &[canonical_id, tag] : canonical_registry_) {
        output << std::hex << std::nouppercase << canonical_id.hi << ':' << canonical_id.lo << ':'
               << std::dec << tag << '\n';
    }
    output.close();
    if (!output)
        return;
    fs::rename(tmp, path, ec);
}

uint64_t Store::canonicalFingerprint() const {
    std::lock_guard<std::mutex> lock(canonical_mutex_);
    return canonicalListingFingerprint(canonical_registry_);
}

bool Store::checkCanonicalFingerprint(uint64_t artifact_fingerprint) const {
    // An artifact with no recorded fingerprint (0) predates D5; there is nothing
    // to cross-check.
    if (artifact_fingerprint == 0)
        return true;
    std::lock_guard<std::mutex> lock(canonical_mutex_);
    if (canonical_registry_.empty())
        return true;
    return artifact_fingerprint == canonicalListingFingerprint(canonical_registry_);
}

void Store::dropInvalid(std::string_view canonical_path) {
    std::error_code ec;
    fs::remove(artifactPath(canonical_path), ec);
    manifest_.remove(canonical_path);
    bumpInvalid();
}

std::optional<Artifact> Store::load(const CanonicalModuleIdentity &module_identity,
                                    const ContentFingerprint &fingerprint) {
    const auto path = artifactPath(module_identity.path);
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        bumpMisses();
        return std::nullopt;
    }
    std::string bytes{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    // A well-formed artifact whose compiler ABI revision or container format
    // differs is rejected with a diagnostic and rebuilt (ADR-0066 D4/I6); only
    // structural problems are treated as a silent miss.
    const auto read_result = zith::zirl::Reader::readDetailed(bytes);
    if (read_result.status == zith::zirl::ReadStatus::VersionMismatch) {
        last_abi_mismatch_ = AbiMismatch{true, read_result.artifact_abi_version,
                                         read_result.artifact_container_version};
        dropInvalid(module_identity.path);
        return std::nullopt;
    }
    last_abi_mismatch_ = AbiMismatch{};
    if (!read_result.artifact) {
        dropInvalid(module_identity.path);
        return std::nullopt;
    }
    auto artifact = std::move(read_result.artifact);
    if (!validateArtifact(*artifact, module_identity, semantic_profile_, fingerprint)) {
        dropInvalid(module_identity.path);
        return std::nullopt;
    }
    // Validate dependencies against the manifest.
    for (const auto &dep : artifact->deps) {
        const auto dep_entry = manifest_.find(dep.canonical_path);
        if (!dep_entry) {
            dropInvalid(module_identity.path);
            return std::nullopt;
        }
        if (dep.public_abi_hi == 0 && dep.public_abi_lo == 0)
            continue;
        if (dep_entry->public_abi_hi != dep.public_abi_hi ||
            dep_entry->public_abi_lo != dep.public_abi_lo) {
            dropInvalid(module_identity.path);
            return std::nullopt;
        }
    }
    bumpHits();
    return std::optional<Artifact>{std::in_place, std::move(*artifact)};
}

std::optional<CacheEntry> Store::loadEntry(const CanonicalModuleIdentity &module_identity,
                                           const ContentFingerprint &fingerprint) {
    auto art = load(module_identity, fingerprint);
    if (!art)
        return std::nullopt;
    CacheEntry entry;
    entry.artifact    = std::move(*art);
    entry.fingerprint = fingerprint;
    entry.state       = CacheEntryState::Hydrated;
    return std::optional<CacheEntry>{std::in_place, std::move(entry)};
}

void Store::store(const Artifact &artifact) {
    const auto path = artifactPath(artifact.module_identity.path);
    zith::zirl::ByteWriter writer;
    (void)zith::zirl::Writer::write(artifact, writer);
    if (writer.size() == 0) {
        bumpInvalid();
        return;
    }

    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        bumpMisses();
        return;
    }
    out.write(reinterpret_cast<const char *>(writer.ptr()),
              static_cast<std::streamsize>(writer.size()));
    out.close();
    if (!out) {
        bumpMisses();
        return;
    }

    ManifestEntry entry;
    entry.canonical_path = artifact.module_identity.path;
    entry.artifact_path  = path;
    entry.public_abi_hi  = artifact.public_abi_hi;
    entry.public_abi_lo  = artifact.public_abi_lo;
    entry.source_fp_hi = static_cast<uint32_t>(artifact.source_fingerprint.primary >> 32U);
    entry.source_fp_lo = static_cast<uint32_t>(artifact.source_fingerprint.primary);
    for (const auto &dep : artifact.deps) {
        entry.dependencies.push_back(dep.canonical_path);
    }
    manifest_.upsert(std::move(entry));
    manifest_.save();
    bumpWrites();
}

void Store::invalidate(std::string_view canonical_path) {
    const auto deps = manifest_.dependentsOf(canonical_path);
    // Collect all paths to evict: original + transitive dependents, deduplicated.
    // Deduplication guards against any overlap between dependentsOf output and
    // the input path, and ensures idempotency over dependency cycles.
    memory::FlatSet<std::string> to_evict;
    to_evict.insert(canonical_path);
    for (const auto &dep : deps)
        to_evict.insert(dep);
    for (const auto &p : to_evict) {
        std::error_code ec;
        fs::remove(artifactPath(p), ec);
        manifest_.remove(p);
    }
    manifest_.save();
    {
        std::lock_guard<std::mutex> lock(metrics_mutex_);
        metrics_.evictions += to_evict.size();
    }
}

StoreMetrics Store::metrics() const {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    return metrics_;
}

std::optional<ManifestEntry> Store::manifestEntry(std::string_view canonical_path) const {
    return manifest_.find(canonical_path);
}

Store::AbiMismatch Store::lastAbiMismatch() const {
    return last_abi_mismatch_;
}

} // namespace zith::cache
