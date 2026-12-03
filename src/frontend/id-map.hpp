#pragma once

// Prototype only (out of tree): small open-addressed sparse map from a 1-based
// id value to an Id. Hidden behind the ExprMap/StmtMap/LocalMap API so the
// macro-expander call sites do not change shape. Inline capacity covers the
// whole template body in practice, so the common path allocates nothing.

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace zith::frontend {

template <typename Id, size_t kInline = 16>
class IdMap {
    static_assert(kInline >= 2, "inline capacity must be at least 2");

    struct Slot {
        uint32_t key = 0; // 0 is the empty marker: real ids are 1-based
        Id value{};
    };

    Slot inlineSlots_[kInline]{};
    std::vector<Slot> heapSlots_;
    size_t count_ = 0;

    Slot *slots() {
        return heapSlots_.empty() ? inlineSlots_ : heapSlots_.data();
    }
    const Slot *slots() const {
        return heapSlots_.empty() ? inlineSlots_ : heapSlots_.data();
    }
    size_t capacity() const {
        return heapSlots_.empty() ? kInline : heapSlots_.size();
    }

    static size_t mix(uint32_t key) {
        uint32_t h = key * 0x9E3779B1u;
        return h ^ (h >> 15);
    }

    void grow() {
        std::vector<Slot> grown((heapSlots_.empty() ? kInline : heapSlots_.size()) * 2);
        const size_t cap = grown.size();
        const Slot *old = slots();
        const size_t oldCap = capacity();
        for (size_t i = 0; i < oldCap; ++i) {
            if (old[i].key == 0)
                continue;
            size_t idx = mix(old[i].key) & (cap - 1);
            while (grown[idx].key != 0)
                idx = (idx + 1) & (cap - 1);
            grown[idx] = old[i];
        }
        heapSlots_ = std::move(grown);
    }

public:
    IdMap() = default;

    [[nodiscard]] Id get(uint32_t key) const {
        if (key == 0)
            return {};
        const Slot *s   = slots();
        const size_t cap = capacity();
        size_t idx      = mix(key) & (cap - 1);
        for (size_t probes = 0; probes < cap; ++probes) {
            if (s[idx].key == key)
                return s[idx].value;
            if (s[idx].key == 0)
                return {};
            idx = (idx + 1) & (cap - 1);
        }
        return {};
    }

    void set(uint32_t key, Id value) {
        if (key == 0)
            return;
        if ((count_ + 1) * 10 >= capacity() * 7)
            grow();
        Slot *s          = slots();
        const size_t cap = capacity();
        size_t idx       = mix(key) & (cap - 1);
        while (s[idx].key != 0) {
            if (s[idx].key == key) {
                s[idx].value = value;
                return;
            }
            idx = (idx + 1) & (cap - 1);
        }
        s[idx].key   = key;
        s[idx].value = value;
        ++count_;
    }

    // Returns the stored value, inserting the result of `factory` when absent.
    template <typename F> Id getOrInsert(uint32_t key, F factory) {
        const Id existing = get(key);
        if (existing)
            return existing;
        const Id created = factory();
        set(key, created);
        return created;
    }
};

} // namespace zith::frontend
