#include "zirl/zirl-instantiation-section.hpp"

namespace zith::zirl {

namespace {

void writeCanonicalIds(const std::vector<cache::CompactCanonicalId> &ids, ByteWriter &w) {
    w.writeU32(static_cast<uint32_t>(ids.size()));
    for (const auto &id : ids) {
        w.writeU64(id.hi);
        w.writeU64(id.lo);
    }
}

bool readCanonicalIds(ByteReader &r, std::vector<cache::CompactCanonicalId> &out) {
    uint32_t count = 0;
    if (!r.readU32(count))
        return false;
    // Each id is 16 bytes; reject an absurd count before resizing.
    if (!r.canReadU32Count(count, 16U))
        return false;
    out.resize(count);
    for (auto &id : out)
        if (!r.readU64(id.hi) || !r.readU64(id.lo))
            return false;
    return true;
}

} // namespace

bool encodeInstantiations(const cache::Artifact &artifact, ByteWriter &w) {
    w.writeU32(static_cast<uint32_t>(artifact.instantiations.size()));
    for (const auto &instance : artifact.instantiations) {
        w.writeBlob(instance.canonical_module);
        w.writeBlob(instance.mangled);
        w.writeBlob(instance.template_name);
        // Structured canonical identities (ADR-0066 I5): owner arguments before
        // the function's own, each as two 64-bit words. The symbol text above is
        // inspection-only and is never read back to reconstruct the identity.
        writeCanonicalIds(instance.owner_arg_ids, w);
        writeCanonicalIds(instance.method_arg_ids, w);
    }
    return true;
}

bool decodeInstantiations(ByteReader &r, cache::Artifact &out) {
    uint32_t n = 0;
    if (!r.readU32(n))
        return false;
    if (!r.canReadU32Count(n))
        return false;
    out.instantiations.resize(n);
    for (auto &instance : out.instantiations) {
        if (!r.readBlob(instance.canonical_module) || !r.readBlob(instance.mangled) ||
            !r.readBlob(instance.template_name))
            return false;
        if (!readCanonicalIds(r, instance.owner_arg_ids) ||
            !readCanonicalIds(r, instance.method_arg_ids))
            return false;
    }
    return true;
}

} // namespace zith::zirl
