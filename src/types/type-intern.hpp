#pragma once

#include "memory/arena.hpp"
#include "memory/dyn-array.hpp"
#include "memory/flat-map.hpp"
#include "memory/string-interner.hpp"
#include "types/type-id.hpp"
#include "types/type-kind.hpp"

#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace zith::types {

struct StructField {
    memory::InternedId name;
    TypeId type;
    uint64_t foreignOffsetBytes = 0;
};

struct StructDef {
    memory::InternedId name;
    memory::DynArray<StructField> fields;
    memory::DynArray<TypeId> args;
    std::string_view defining_module;
    /// Validated C-record byte layout, populated only for foreign records whose
    /// libclang layout was proven on the parse target.
    bool hasForeignLayout      = false;
    bool foreignAbiIsSingleI64 = false;
    uint64_t foreignSizeBytes  = 0;
    uint64_t foreignAlignBytes = 0;
    uint32_t explicitAlignmentBytes = 0;
    /// True for a `component` (the future `pod`). A component is C-compatible:
    /// its field order is layout, so `canonicalTypeId` hashes its fields in
    /// declaration order and includes the kind (ADR-0066 D6). Ordinary structs
    /// keep the size-then-name canonical order.
    bool isComponent = false;
};

struct EnumVariantDef {
    memory::InternedId name;
    int64_t discriminant;
};

struct EnumDef {
    memory::InternedId name;
    TypeId underlying;
    memory::DynArray<EnumVariantDef> variants;
    std::string_view defining_module;
};

struct UnionDef {
    memory::InternedId name;
    bool is_tagged;
    memory::DynArray<TypeId> members;
    std::string_view defining_module;
};

struct CanonicalTagMapping {
    TypeCanonicalId id;
    uint32_t tag = 0;
};

class TypeIntern {
    memory::Arena &arena_;
    memory::StringInterner &interner_;
    memory::DynArray<TypeData> types_;
    memory::DynArray<size_t> hashes_;
    memory::DynArray<StructDef> struct_defs_;
    memory::DynArray<EnumDef> enum_defs_;
    memory::DynArray<UnionDef> union_defs_;
    /// Bare-name registry for module-scoped lookups (a struct/enum/union
    /// declared in `current_module_`) and for C-interop types, which have no
    /// Zith module and keep one global entry per bare name.
    memory::FlatMap<memory::InternedId, TypeId> named_types_;
    /// Module-qualified registry keyed by the defining module's canonical key.
    /// Two same-named types from two modules get distinct ids so a generic call
    /// through one owner cannot collapse onto the other's implementation and
    /// the canonical-type intrinsic reports them distinct (ADR-0066 D1/D6).
    memory::FlatMap<std::string, TypeId> named_types_by_module_;
    std::string current_module_;
    std::map<std::pair<uint64_t, uint64_t>, uint32_t> canonical_tags_;

    size_t computeHash(const TypeData &data);
    /// Registry access keyed by (module, name). An empty module uses the
    /// bare-name map, so C-interop and module-less lookups stay global.
    TypeId lookupNamedIn(std::string_view name, std::string_view module) const;
    void insertNamedIn(std::string_view name, std::string_view module, TypeId id);
    /// One definition routine shared by the bare and module-qualified
    /// registration paths so the two registries never diverge.
    TypeId defineNamed(std::string_view name, TypeKind kind, std::string_view module);
    /// Create a fresh composite definition without consulting any registry.
    /// The caller owns insertion, so the bare and module-qualified paths can
    /// mint a distinct id for a homonym.
    TypeId createStruct(std::string_view name);
    TypeId createEnum(std::string_view name, TypeId underlying);
    TypeId createUnion(std::string_view name, bool is_tagged);

public:
    explicit TypeIntern(memory::Arena &arena, memory::StringInterner &interner);

    // ── Intern existing TypeData ─────────────────────────────────
    TypeId intern(TypeData data);
    /// Rebuild a table row without deduplication. Used by the flat HIR decoder
    /// so positional type ids survive an encode/decode round-trip: `intern`
    /// would collapse structurally equal rows and shift every later id.
    void appendPositional(TypeData data);

    // ── Convenience intern helpers ───────────────────────────────
    TypeId internInt(IntWidth w);
    TypeId internFloat(FloatWidth w);
    TypeId internPtr(TypeId pointee, bool is_mut = false,
                     OwnershipKind ownership = OwnershipKind::Default);
    TypeId internArray(TypeId elem, uint32_t count);
    TypeId internFn(memory::DynArray<TypeId> &params, TypeId ret);
    TypeId internFn(std::span<const TypeId> params, TypeId ret);
    TypeId internOptional(TypeId inner);
    TypeId internFailable(TypeId inner);
    TypeId internOpaqueTagged();
    TypeId internAlias(TypeId target);
    TypeId internNominal(std::string_view name, TypeId target);
    TypeId internTrait(std::string_view name);
    TypeId internQualified(TypeId inner, OwnershipKind ownership, bool is_mut = false);
    TypeId internTypeVar();
    TypeId internUnknown();
    TypeId registerNamedType(std::string_view name, TypeKind kind);
    void registerTypeAlias(std::string_view name, TypeId target);
    TypeId lookupNamedType(std::string_view name) const;
    /// Module-aware named-type registry. The module-qualified entry is the
    /// authority when a module is supplied: it keys a type to its defining
    /// module so homonyms stay distinct. The bare-name map keeps one entry for
    /// the no-module (C-interop) case and is only consulted when no module is
    /// given, so a homonym can never leak across modules.
    TypeId registerNamedType(std::string_view name, TypeKind kind, std::string_view module);
    TypeId lookupNamedType(std::string_view name, std::string_view module) const;
    void registerTypeAlias(std::string_view name, TypeId target, std::string_view module);
    TypeId internSlice(TypeId elem);
    TypeId internEnum(TypeId def_id);
    TypeId internUnion(TypeId def_id);
    TypeId internPack(memory::DynArray<TypeId> &members,
                      memory::DynArray<memory::InternedId> &names);
    TypeId internPack(std::span<const TypeId> members, std::span<const std::string_view> names);
    TypeId internSum(std::span<const TypeId> members);
    TypeId internSum(memory::DynArray<TypeId> &members);
    TypeId internDyn(TypeId target, size_t method_count = 0);
    TypeId internGenericParam(std::string_view owner_name, uint32_t param_index);
    [[nodiscard]] std::string_view genericParamOwnerName(memory::InternedId owner_name) const;
    TypeId internIncomplete(TypeId base, memory::DynArray<TypeId> &args);
    TypeId internIncomplete(TypeId base, std::span<const TypeId> args);

    /// Canonical id lookup plus persistent tag for opaque runtime use.  The
    /// caller normally calls this once per HIR opaque node; `tag` is the
    /// project-local value from the cache registry when one already exists,
    /// otherwise the in-memory registry assigns a stable tag for this session.
    uint32_t canonicalTag(TypeCanonicalId id, uint32_t tag);
    void setCanonicalTag(TypeCanonicalId id, uint32_t tag);
    [[nodiscard]] std::vector<CanonicalTagMapping> canonicalTagSnapshot() const;

    // ── Struct definition helpers ─────────────────────────────────
    TypeId defineStruct(std::string_view name);
    /// Module-qualified variant. A homonym declared in another module gets a
    /// distinct id; the bare-name map is still updated as a fallback.
    TypeId defineStruct(std::string_view name, std::string_view module);
    void addField(TypeId struct_type, std::string_view field_name, TypeId field_type,
                  uint64_t foreign_offset_bytes = 0);
    /// Records the concrete generic arguments carried by a reified struct.
    void setTypeArgs(TypeId struct_type, std::span<const TypeId> args);
    void setExplicitAlignment(TypeId struct_type, uint32_t alignment_bytes);
    /// Marks a named struct as a C-compatible `component`/`pod`. The flag feeds
    /// canonical identity only (ADR-0066 D6); it does not change the emitted
    /// layout, which already uses declaration order for every struct.
    void setStructIsComponent(TypeId struct_type, bool is_component);
    /// Records the module that declares a named type. Non-empty first write wins.
    void setDefiningModule(TypeId type, std::string_view module);
    [[nodiscard]] std::string_view definingModuleOf(TypeId type) const;
    /// Marks a named struct as a validated C-by-value record. The caller must
    /// pass the libclang-verified byte size/alignment and the public ABI shape
    ///; non-foreign structs keep the native aggregate ABI.
    void setForeignLayout(TypeId struct_type, uint64_t size_bytes, uint64_t align_bytes,
                          bool single_i64_abi);
    [[nodiscard]] bool hasForeignLayout(TypeId struct_type) const;
    [[nodiscard]] bool foreignAbiIsSingleI64(TypeId struct_type) const;
    [[nodiscard]] uint64_t foreignSizeBytes(TypeId struct_type) const;
    [[nodiscard]] uint64_t foreignAlignBytes(TypeId struct_type) const;

    const StructDef &getStructDef(TypeId struct_type) const;
    StructDef &getStructDef(TypeId struct_type);
    const StructDef *lookupStructDef(uint32_t def_id) const noexcept;
    [[nodiscard]] size_t structDefCount() const noexcept {
        return struct_defs_.size();
    }
    size_t fieldCount(TypeId struct_type) const;
    const StructField &getField(TypeId struct_type, size_t index) const;
    bool hasField(TypeId struct_type, std::string_view name);
    TypeId fieldType(TypeId struct_type, std::string_view name);
    size_t fieldIndex(TypeId struct_type, std::string_view name) const;
    /// Pack members have the same aggregate shape as a struct for HIR and
    /// codegen; the helpers below accept both `TypeStruct` and `TypePack`.
    size_t memberCount(TypeId type) const;
    StructField memberAt(TypeId type, size_t index) const;
    int memberIndex(TypeId type, std::string_view name) const;

    TypeId defineEnum(std::string_view name, TypeId underlying);
    TypeId defineEnum(std::string_view name, TypeId underlying, std::string_view module);
    void setEnumUnderlying(TypeId enum_type, TypeId underlying);
    void addEnumVariant(TypeId enum_type, std::string_view name, int64_t discriminant);
    const EnumDef &getEnumDef(TypeId enum_type) const;
    EnumDef &getEnumDef(TypeId enum_type);
    const EnumDef *lookupEnumDef(uint32_t def_id) const noexcept;
    [[nodiscard]] size_t enumDefCount() const noexcept {
        return enum_defs_.size();
    }
    bool enumValue(TypeId enum_type, std::string_view name, int64_t &value) const;

    TypeId defineUnion(std::string_view name, bool is_tagged);
    TypeId defineUnion(std::string_view name, bool is_tagged, std::string_view module);
    void addUnionMember(TypeId union_type, TypeId member);
    const UnionDef &getUnionDef(TypeId union_type) const;
    UnionDef &getUnionDef(TypeId union_type);
    const UnionDef *lookupUnionDef(uint32_t def_id) const noexcept;
    [[nodiscard]] size_t unionDefCount() const noexcept {
        return union_defs_.size();
    }

    // ── Query ────────────────────────────────────────────────────
    void setCurrentModule(std::string_view module);
    [[nodiscard]] const std::string &currentModule() const noexcept {
        return current_module_;
    }
    const TypeData &lookup(TypeId id) const;
    TypeKind kindOf(TypeId id) const;
    size_t count() const noexcept;
    const memory::StringInterner &interner() const noexcept {
        return interner_;
    }
};

/// Safe default returned by `getUnionDef` when the requested type is not a
/// defined union. Callers should prefer `lookupUnionDef` when they already
/// hold a def id. The static arena keeps the member DynArray valid for the
/// whole process; this default contains no members.
inline const UnionDef &emptyUnionDef() {
    static memory::Arena *arena = new memory::Arena;
    static const UnionDef *def =
        new UnionDef{memory::InternedId{0}, false, memory::DynArray<TypeId>(*arena), {}};
    return *def;
}

} // namespace zith::types
