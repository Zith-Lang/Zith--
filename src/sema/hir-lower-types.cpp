#include "sema/hir-lower-modern.hpp"

#include "cache/cache.hpp"
#include "cinterop/c-header.hpp"
#include "diagnostics/error-codes.hpp"
#include "sema/hir-lower-utils.hpp"
#include "sema/op-mapping.hpp"
#include "types/type-canonical.hpp"
#include "types/type-kind.hpp"

#include <algorithm>
#include <map>
#include <vector>

namespace zith::sema {
namespace modern {

uint32_t HirLowerModern::lowerTypeSize(types::TypeId type) const noexcept {
    return types::typeByteCount(types_, type);
}

uint32_t HirLowerModern::lowerTypeAlign(types::TypeId type) const noexcept {
    return types::typeAlignBytes(types_, type);
}

uint32_t HirLowerModern::tagByteCount(uint32_t member_count) noexcept {
    return types::tagByteCount(member_count);
}

types::TypeId HirLowerModern::tagType(types::TypeIntern &types, uint32_t member_count) noexcept {
    if (member_count <= 0xFFU)
        return types.internInt(types::IntWidth::U8);
    if (member_count <= 0xFFFFU)
        return types.internInt(types::IntWidth::U16);
    return types.internInt(types::IntWidth::U32);
}

types::TypeId HirLowerModern::lowerTagType(types::TypeId type, types::TypeIntern &types,
                                           uint32_t member_count) noexcept {
    const auto *union_type = std::get_if<types::TypeUnion>(&types.lookup(type));
    if (union_type == nullptr)
        return types::kInvalidType;
    const auto *def = types.lookupUnionDef(union_type->def_id);
    if (def == nullptr || !def->is_tagged)
        return types::kInvalidType;
    return tagType(types, member_count);
}

uint32_t HirLowerModern::taggedMemberIndex(types::TypeId union_type,
                                           types::TypeId member) noexcept {
    if (types_.kindOf(union_type) != types::TypeKind::Union)
        return ~0U;
    const auto *union_data = std::get_if<types::TypeUnion>(&types_.lookup(union_type));
    if (union_data == nullptr)
        return ~0U;
    const auto *def = types_.lookupUnionDef(union_data->def_id);
    if (def == nullptr || !def->is_tagged)
        return ~0U;
    uint32_t index = 0;
    for (const auto candidate : def->members) {
        if (candidate == member)
            return index;
        ++index;
    }
    return ~0U;
}

hir::HirExprId HirLowerModern::rebuildTaggedUnion(types::TypeId union_type, hir::HirExprId value,
                                                  uint32_t member_index) {
    const auto *union_data = std::get_if<types::TypeUnion>(&types_.lookup(union_type));
    if (union_data == nullptr)
        return hir::kInvalidHirExpr;
    const auto *def = types_.lookupUnionDef(union_data->def_id);
    if (def == nullptr || !def->is_tagged)
        return hir::kInvalidHirExpr;
    const auto &members = def->members;
    hir::HirUnionCast cast;
    cast.value        = value;
    cast.from         = member_index < members.size() ? members[member_index] : types::kInvalidType;
    cast.to           = union_type;
    cast.member_index = member_index;
    cast.safety       = hir::HirSafetyMode::Intrinsic;
    return addExpr(std::move(cast));
}

types::TypeId HirLowerModern::lowerType(sema::modern::TypeId type) {
    if (!type)
        return types::kErrorType;
    // Nominal placeholders must lower to the completed type, not to Unknown.
    type = sema_.typeTable().canonical(type);
    if (const auto *cached = lowered_types_.get(type.intern_seq))
        return *cached;

    types::TypeId lowered = types::kErrorType;
    switch (sema_.typeTable().kindOf(type)) {
    case TypeKind::Error:
    case TypeKind::Invalid:
        lowered = types::kErrorType;
        break;
    case TypeKind::Void:
        lowered = types::kVoidType;
        break;
    case TypeKind::Never:
        lowered = types::kNeverType;
        break;
    case TypeKind::Bool:
        lowered = types::kBoolType;
        break;
    case TypeKind::Char:
        lowered = types::kCharType;
        break;
    case TypeKind::Integer: {
        const auto *integer = sema_.typeTable().integer(type);
        lowered             = integer != nullptr
                                  ? types_.internInt(sema::mapIntegerWidth(integer->bits, integer->isSigned))
                                  : types::kErrorType;
        break;
    }
    case TypeKind::Float: {
        const auto *floating = sema_.typeTable().float_kind(type);
        lowered = floating != nullptr ? types_.internFloat(sema::mapFloatWidth(floating->bits))
                                      : types::kErrorType;
        break;
    }
    case TypeKind::String:
        lowered = types_.internPtr(types::kCharType);
        break;
    case TypeKind::Pointer: {
        const auto *pointer = sema_.typeTable().pointer(type);
        if (pointer == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        const auto pointee = sema_.typeTable().canonical(pointer->pointee);
        if (sema_.typeTable().kindOf(pointee) == TypeKind::Enum) {
            const std::string_view name = sema_.typeTable().namedTypeName(pointee);
            const auto *foreign         = foreignEnumForName(name);
            if (foreign != nullptr && foreign->enumUnderlying == nullptr) {
                // An incomplete foreign enum is valid as an opaque pointer
                // target, but must not be cached as a by-value type.
                const std::string_view defining_module = sema_.typeTable().definingModule(pointee);
                const auto opaque =
                    types_.registerNamedType(name, types::TypeKind::Enum, defining_module);
                types_.setDefiningModule(opaque, defining_module);
                lowered = types_.internPtr(opaque);
                break;
            }
        }
        lowered = types_.internPtr(lowerType(pointer->pointee));
        break;
    }
    case TypeKind::Optional: {
        const auto *optional = sema_.typeTable().optional(type);
        if (optional == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        const auto *qualified =
            sema_.typeTable().qualified(sema_.typeTable().canonical(optional->inner));
        if (qualified != nullptr &&
            (qualified->ownership == types::OwnershipKind::Lend ||
             qualified->ownership == types::OwnershipKind::View)) {
            // Borrowed optional payloads are nullable references in HIR, not
            // copies of the referenced value.
            const auto pointer = types_.internPtr(lowerType(qualified->inner), qualified->isMut,
                                                  qualified->ownership);
            lowered            = types_.internOptional(pointer);
        } else {
            lowered = types_.internOptional(lowerType(optional->inner));
        }
        break;
    }
    case TypeKind::Array: {
        const auto *array = sema_.typeTable().array(type);
        lowered           = array != nullptr ? types_.internArray(lowerType(array->element),
                                                                  static_cast<uint32_t>(array->size))
                                             : types::kErrorType;
        break;
    }
    case TypeKind::Function:
    case TypeKind::State: {
        const auto *fn = sema_.typeTable().function(type);
        if (fn == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        memory::DynArray<types::TypeId> params(arena_);
        params.reserve(fn->params.size());
        for (const auto param : fn->params)
            params.push(lowerType(param));
        lowered = types_.internFn(params, lowerType(fn->result));
        break;
    }
    case TypeKind::Struct: {
        const auto *structure = sema_.typeTable().struct_type(type);
        if (structure != nullptr) {
            // Register the name module-qualified so two same-named structs from
            // two modules keep distinct ids (ADR-0066 D1/D6). A bare-name
            // lookup would collapse them onto the last declaration.
            const std::string_view defining_module = sema_.typeTable().definingModule(type);
            lowered = types_.registerNamedType(structure->name, types::TypeKind::Struct,
                                               defining_module);
            types_.setDefiningModule(lowered, defining_module);
            types_.setExplicitAlignment(lowered, structure->explicit_alignment);
            // Propagate the component/pod kind so canonical identity can hash a
            // component's fields in declaration order and distinguish it from a
            // homonym struct (ADR-0066 D6). Layout is unchanged.
            types_.setStructIsComponent(lowered, structure->isComponent);
            if (!structure->args.empty()) {
                memory::DynArray<types::TypeId> lowered_args(arena_);
                lowered_args.reserve(structure->args.size());
                for (const auto arg : structure->args)
                    lowered_args.push(lowerType(arg));
                types_.setTypeArgs(lowered, lowered_args);
            }
            // Register the name (done above) before lowering field types so self-referential
            // structs (`next: *Node`) terminate. Fields are copied once, on first lowering.
            if (types_.fieldCount(lowered) == 0U && structure->fields.size() != 0U) {
                lowered_types_.insert(type.intern_seq, lowered);
                for (size_t index = 0; index < structure->fields.size(); ++index) {
                    const auto field_name = index < structure->field_names.size()
                                                ? structure->field_names[index]
                                                : std::string_view{};
                    types_.addField(lowered, field_name, lowerType(structure->fields[index]));
                }
            }
            break;
        }
        const std::string_view name = sema_.typeTable().namedTypeName(type);
        if (const auto *foreign = foreignRecordForName(name); foreign != nullptr) {
            const std::string_view defining_module = sema_.typeTable().definingModule(type);
            lowered = types_.registerNamedType(name, types::TypeKind::Struct, defining_module);
            types_.setDefiningModule(lowered, defining_module);
            if (types_.fieldCount(lowered) == 0U && foreign->hasVerifiedLayout) {
                lowered_types_.insert(type.intern_seq, lowered);
                types_.setForeignLayout(lowered, foreign->sizeBytes, foreign->alignBytes,
                                        foreign->abiIsSingleI64);
                fillForeignStruct(lowered, *foreign);
            }
            break;
        }
        lowered = types::kErrorType;
        break;
    }
    case TypeKind::Enum: {
        const std::string_view name = sema_.typeTable().namedTypeName(type);
        if (const auto *foreign = foreignEnumForName(name); foreign != nullptr) {
            lowered = lowerForeignType(*foreign);
            if (lowered != types::kErrorType)
                types_.setDefiningModule(lowered, sema_.typeTable().definingModule(type));
            break;
        }
        const auto *enumeration = sema_.typeTable().enum_type(type);
        if (enumeration == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        // Register the named enum with its underlying type and variants so codegen can
        // lower it to the underlying integer instead of `void` (a plain registerNamedType
        // would leave the underlying as kErrorType).
        const std::string_view defining_module = sema_.typeTable().definingModule(type);
        lowered = types_.defineEnum(enumeration->name, lowerType(enumeration->underlying),
                                    defining_module);
        types_.setDefiningModule(lowered, defining_module);
        for (size_t i = 0; i < enumeration->variant_names.size(); ++i)
            types_.addEnumVariant(lowered, enumeration->variant_names[i],
                                  enumeration->discriminants[i]);
        break;
    }
    case TypeKind::Union: {
        const std::string_view name = sema_.typeTable().namedTypeName(type);
        if (const auto *foreign = foreignUnionForName(name); foreign != nullptr) {
            const std::string_view defining_module = sema_.typeTable().definingModule(type);
            lowered = types_.defineUnion(name, /*is_tagged=*/false, defining_module);
            types_.setDefiningModule(lowered, defining_module);
            if (types_.getUnionDef(lowered).members.size() == 0U && foreign->hasVerifiedLayout) {
                lowered_types_.insert(type.intern_seq, lowered);
                fillForeignUnion(lowered, *foreign);
            }
            break;
        }
        const auto *union_type = sema_.typeTable().union_type(type);
        if (union_type == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        const std::string_view defining_module = sema_.typeTable().definingModule(type);
        lowered = types_.defineUnion(union_type->name, union_type->is_tagged, defining_module);
        types_.setDefiningModule(lowered, defining_module);
        const auto *lowered_union = std::get_if<types::TypeUnion>(&types_.lookup(lowered));
        const auto *def =
            lowered_union != nullptr ? types_.lookupUnionDef(lowered_union->def_id) : nullptr;
        if (def != nullptr && def->members.size() == 0U) {
            lowered_types_.insert(type.intern_seq, lowered);
            for (const auto member : union_type->members)
                types_.addUnionMember(lowered, lowerType(member));
        }
        break;
    }
    case TypeKind::Trait: {
        const auto *trait = sema_.typeTable().trait(type);
        lowered = trait != nullptr ? types_.internTrait(trait->name) : types::kErrorType;
        break;
    }
    case TypeKind::TypeVar:
    case TypeKind::Unknown:
        lowered = types_.internUnknown();
        break;
    case TypeKind::GenericParam: {
        uint32_t decl_id   = 0;
        uint32_t param_idx = 0;
        sema_.typeTable().genericParamOrigin(type, &decl_id, &param_idx);
        if (current_module_ == nullptr || current_module_->frontend == nullptr ||
            current_module_->source == nullptr || decl_id == 0U ||
            decl_id > current_module_->frontend->declarations().size()) {
            lowered = types::kErrorType;
            break;
        }
        const auto &owner = current_module_->frontend->declarations()[decl_id - 1U];
        std::string owner_identity = current_module_->source->canonicalPath + "::";
        if (!owner.ownerName.empty())
            owner_identity += owner.ownerName + ".";
        if (!owner.parentName.empty())
            owner_identity += owner.parentName + "$local.";
        owner_identity += owner.name;
        if (owner.kind == frontend::DeclKind::Function)
            owner_identity += frontend::functionSignature(*current_module_->frontend, owner);
        lowered = types_.internGenericParam(owner_identity, param_idx);
        break;
    }
    case TypeKind::Incomplete: {
        const auto *incomplete = sema_.typeTable().incomplete(type);
        if (incomplete == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        memory::DynArray<types::TypeId> args(arena_);
        args.reserve(incomplete->args.size());
        for (const auto arg : incomplete->args)
            args.push(lowerType(arg));
        lowered = types_.internIncomplete(lowerType(incomplete->base), args);
        break;
    }
    case TypeKind::Sum: {
        const auto *sum = sema_.typeTable().sum(type);
        if (sum == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        memory::DynArray<types::TypeId> members(arena_);
        members.reserve(sum->members.size());
        for (const auto member : sum->members)
            members.push(lowerType(member));
        lowered = types_.internSum(members);
        break;
    }
    case TypeKind::Slice: {
        const auto *slice = sema_.typeTable().slice(type);
        lowered =
            slice != nullptr ? types_.internSlice(lowerType(slice->element)) : types::kErrorType;
        break;
    }
    case TypeKind::Failable: {
        const auto *failable = sema_.typeTable().failable(type);
        lowered = failable != nullptr ? types_.internFailable(lowerType(failable->inner))
                                      : types::kErrorType;
        break;
    }
    case TypeKind::Pack: {
        const auto *pack = sema_.typeTable().pack(type);
        if (pack == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        memory::DynArray<types::TypeId> members(arena_);
        memory::DynArray<memory::InternedId> names(arena_);
        members.reserve(pack->members.size());
        names.reserve(pack->names.size());
        for (const auto member : pack->members)
            members.push(lowerType(member));
        for (const auto name : pack->names)
            names.push(interner_.intern(name));
        lowered = types_.internPack(members, names);
        break;
    }
    case TypeKind::Dyn: {
        const auto *dyn = sema_.typeTable().dyn_type(type);
        lowered = dyn != nullptr ? types_.internDyn(lowerType(dyn->target), dyn->method_count)
                                 : types::kErrorType;
        break;
    }
    case TypeKind::Opaque: {
        lowered = types_.internOpaqueTagged();
        break;
    }
    case TypeKind::Alias: {
        const auto *alias = sema_.typeTable().alias(type);
        lowered           = alias != nullptr ? lowerType(alias->target) : types::kErrorType;
        break;
    }
    case TypeKind::Nominal: {
        const auto *nom = sema_.typeTable().nominal(type);
        if (nom == nullptr) {
            lowered = types::kErrorType;
            break;
        }
        const std::string_view defining_module = sema_.typeTable().definingModule(type);
        lowered = types_.defineStruct(nom->name, defining_module);
        types_.setDefiningModule(lowered, defining_module);
        if (types_.fieldCount(lowered) == 0U) {
            lowered_types_.insert(type.intern_seq, lowered);
            types_.addField(lowered, "", lowerType(nom->target));
        }
        break;
    }
    case TypeKind::Qualified: {
        // HIR and codegen do not represent ownership: strip to the inner type.
        const auto *qual = sema_.typeTable().qualified(type);
        lowered          = qual != nullptr ? lowerType(qual->inner) : types::kErrorType;
        break;
    }
    }

    lowered_types_.insert(type.intern_seq, lowered);
    return lowered;
}

sema::modern::TypeId HirLowerModern::lowerTypeExprConcrete(frontend::TypeExprId id) {
    if (!id || current_module_ == nullptr || current_module_->frontend == nullptr)
        return sema::modern::kInvalidTypeId;
    sema::modern::TypeId lowered = sema::modern::kInvalidTypeId;
    // Qualified names (`mod.Type`) resolve through import bindings, which the
    // raw TypeTable lowering cannot see, and a concrete generic application
    // (`Box<i32>`) must be monomorphized rather than lowered to its template.
    // The raw `TypeTable::lowerTypeExprBare` does neither (it ignores
    // `.arguments` and returns the registered template), so a layout intrinsic
    // or cast over a generic instance would query the template's layout. Defer
    // both to the module sema, which instantiates the template.
    //
    // A generic application whose arguments still mention a type parameter
    // (`Slot<T>` inside `fn f<T>`) must NOT be routed through the module sema:
    // instantiating the template with an unresolved `GenericParam` argument
    // makes codegen loop. For that case fall through to the raw lowering, which
    // returns the template; `substituteCurrentInstance` below then reifies the
    // concrete instance from the enclosing body's arguments.
    if (id.value <= current_module_->frontend->typeExpressions().size()) {
        const auto &type_expr = current_module_->frontend->typeExpressions()[id.value - 1U];
        // A generic application is concrete when none of its (nested) argument
        // leaves names a type parameter that is in scope for the function being
        // lowered. `Box<i32>` is concrete and must be monomorphized; `Slot<T>`
        // inside `fn f<T>` is not, and instantiating it with the unresolved
        // parameter makes codegen loop. In that case fall through to the raw
        // lowering (which returns the template) and let
        // `substituteCurrentInstance` below reify the enclosing instance.
        const auto &snapshot = *current_module_->frontend;
        const auto mentions_generic_param = [&](const auto &self,
                                                const frontend::TypeExpression &expr) -> bool {
            if (expr.kind == frontend::TypeExprKind::Name && expr.segments.empty() &&
                expr.arguments.empty()) {
                if (current_fn_decl_ != nullptr) {
                    for (const auto &param : current_fn_decl_->genericParams) {
                        if (param.name == expr.name)
                            return true;
                    }
                }
                if (current_fn_decl_ != nullptr && !current_fn_decl_->ownerName.empty()) {
                    for (const auto &decl : snapshot.declarations()) {
                        if (decl.name != current_fn_decl_->ownerName ||
                            decl.id.value == current_fn_decl_->id.value)
                            continue;
                        for (const auto &param : decl.genericParams) {
                            if (param.name == expr.name)
                                return true;
                        }
                        break;
                    }
                }
                return false;
            }
            for (const auto argument : expr.arguments) {
                if (argument && argument.value <= snapshot.typeExpressions().size() &&
                    self(self, snapshot.typeExpressions()[argument.value - 1U]))
                    return true;
            }
            return false;
        };
        // Qualified names always go through the module sema (import bindings),
        // as before. Only an unqualified generic application is gated on the
        // concrete-argument check above. A compound expression that mentions a
        // type parameter (`[4]T`, `?T`) also defers to the module sema: the raw
        // table path has no scope for the parameter and would build
        // `[4]<invalid>`, whose layout loops. The enclosing declaration is set
        // on the module sema so the parameter resolves, and
        // `substituteCurrentInstance` reifies the instance afterwards.
        const bool compound_mentions_param =
            type_expr.kind != frontend::TypeExprKind::Name &&
            mentions_generic_param(mentions_generic_param, type_expr);
        const bool needs_module_sema =
            type_expr.kind == frontend::TypeExprKind::Name
                ? (!type_expr.segments.empty() || !type_expr.arguments.empty())
                : compound_mentions_param;
        if (needs_module_sema) {
            if (PerModuleSema *module_sema = sema_.findModuleSema(current_module_->key)) {
                const uint32_t saved_decl = module_sema->currentDeclId_;
                if (current_fn_decl_ != nullptr)
                    module_sema->currentDeclId_ = current_fn_decl_->id.value;
                lowered = module_sema->lowerTypeExpr(id);
                module_sema->currentDeclId_ = saved_decl;
            }
        }
    }
    if (!lowered)
        lowered = sema_.typeTable().lowerTypeExpr(*current_module_->frontend, id);
    if (!lowered && current_fn_decl_ != nullptr &&
        id.value <= current_module_->frontend->typeExpressions().size()) {
        const auto &type_expr = current_module_->frontend->typeExpressions()[id.value - 1U];
        if (type_expr.kind == frontend::TypeExprKind::Name && type_expr.arguments.empty()) {
            const auto findGenericParam = [&](const frontend::Declaration &decl) {
                for (size_t i = 0; i < decl.genericParams.size(); ++i) {
                    if (decl.genericParams[i].name == type_expr.name)
                        return sema_.typeTable().internGenericParam(decl.id.value,
                                                                    static_cast<uint32_t>(i));
                }
                return sema::modern::kInvalidTypeId;
            };
            if (!current_fn_decl_->ownerName.empty()) {
                for (const auto &decl : current_module_->frontend->declarations()) {
                    if (decl.name == current_fn_decl_->ownerName &&
                        decl.id.value != current_fn_decl_->id.value) {
                        lowered = findGenericParam(decl);
                        break;
                    }
                }
            }
            if (!lowered)
                lowered = findGenericParam(*current_fn_decl_);
        }
    }
    if (lowered && current_instantiation_ != nullptr && current_instance_ != nullptr)
        lowered = substituteCurrentInstance(lowered);
    return lowered;
}

types::TypeId HirLowerModern::lowerForeignType(const cinterop::Type &type) {
    switch (type.kind) {
    case cinterop::TypeKind::Void:
        return types::kVoidType;
    case cinterop::TypeKind::Bool:
        return types::kBoolType;
    case cinterop::TypeKind::Integer:
        if (type.isChar)
            return types::kCharType;
        return types_.internInt(sema::mapIntegerWidth(type.bits, type.isSigned));
    case cinterop::TypeKind::Float:
        return types_.internFloat(sema::mapFloatWidth(type.bits));
    case cinterop::TypeKind::Pointer: {
        // Mirrors `PerModuleSema::lowerForeignType`: a C pointer is `?*T`, which the
        // niche layout emits as the bare pointer.
        const types::TypeId pointee =
            type.pointee ? lowerForeignPointee(*type.pointee) : types::kErrorType;
        return types_.internOptional(types_.internPtr(pointee));
    }
    case cinterop::TypeKind::Record: {
        if (!type.hasVerifiedLayout) {
            diags_.reportError(diagnostics::err::InvalidIR,
                               "unsupported C ABI: record '" + type.name +
                                   "' is used by value without a verified layout",
                               {});
            return types::kErrorType;
        }
        const types::TypeId lowered = types_.registerNamedType(
            type.name, types::TypeKind::Struct, types_.currentModule());
        if (types_.kindOf(lowered) == types::TypeKind::Struct && types_.fieldCount(lowered) == 0U &&
            type.hasVerifiedLayout) {
            types_.setForeignLayout(lowered, type.sizeBytes, type.alignBytes, type.abiIsSingleI64);
            fillForeignStruct(lowered, type);
        }
        return lowered;
    }
    case cinterop::TypeKind::Union: {
        if (!type.hasVerifiedLayout) {
            diags_.reportError(diagnostics::err::InvalidIR,
                               "unsupported C ABI: union '" + type.name +
                                   "' is used by value without a verified layout",
                               {});
            return types::kErrorType;
        }
        const types::TypeId lowered =
            types_.defineUnion(type.name, /*is_tagged=*/false, types_.currentModule());
        if (types_.getUnionDef(lowered).members.size() == 0U)
            fillForeignUnion(lowered, type);
        return lowered;
    }
    case cinterop::TypeKind::Enum: {
        // A C enum value is carried by its underlying integer type.  Without it
        // the enum would lower to `void` and the LLVM verifier would reject the
        // declaration (or the backend would loop).  Reject an enum with no known
        // underlying instead of emitting an unproven ABI.
        if (type.enumUnderlying == nullptr) {
            diags_.reportError(diagnostics::err::InvalidIR,
                               "unsupported C ABI: enum '" + type.name +
                                   "' is used by value without a known underlying type",
                               {});
            return types::kErrorType;
        }
        const types::TypeId underlying = lowerForeignType(*type.enumUnderlying);
        const types::TypeId lowered =
            types_.defineEnum(type.name, underlying, types_.currentModule());
        types_.setEnumUnderlying(lowered, underlying);
        return lowered;
    }
    }
    return types::kErrorType;
}

const cinterop::Type *HirLowerModern::foreignRecordForName(std::string_view name) const noexcept {
    const auto *cached = foreign_record_types_.get(interner_.intern(name));
    return cached != nullptr ? *cached : nullptr;
}

const cinterop::Type *HirLowerModern::foreignUnionForName(std::string_view name) const noexcept {
    const auto *cached = foreign_union_types_.get(interner_.intern(name));
    return cached != nullptr ? *cached : nullptr;
}

const cinterop::Type *HirLowerModern::foreignEnumForName(std::string_view name) const noexcept {
    const auto *cached = foreign_enum_types_.get(interner_.intern(name));
    return cached != nullptr ? *cached : nullptr;
}

void HirLowerModern::fillForeignStruct(types::TypeId lowered, const cinterop::Type &record) {
    for (const auto &field : record.recordFields) {
        if (field.type == nullptr)
            continue;
        const types::TypeId field_type = lowerForeignType(*field.type);
        if (field_type == types::kErrorType)
            continue;
        types_.addField(lowered, field.name, field_type, field.offsetBits / 8U);
    }
}

void HirLowerModern::fillForeignUnion(types::TypeId lowered, const cinterop::Type &union_type) {
    for (const auto &member : union_type.recordFields) {
        if (member.type == nullptr)
            continue;
        const types::TypeId member_type = lowerForeignType(*member.type);
        if (member_type == types::kErrorType)
            continue;
        types_.addUnionMember(lowered, member_type);
    }
}

types::TypeId HirLowerModern::lowerForeignPointee(const cinterop::Type &type) {
    if (type.kind == cinterop::TypeKind::Record) {
        // A pointer to a C record has a bare pointer ABI even when the record
        // layout itself is not needed by the caller.
        return types_.registerNamedType(type.name, types::TypeKind::Struct, types_.currentModule());
    }
    if (type.kind == cinterop::TypeKind::Union) {
        // A pointer to a C union needs nominal identity but not its value layout.
        return types_.registerNamedType(type.name, types::TypeKind::Union, types_.currentModule());
    }
    if (type.kind == cinterop::TypeKind::Enum) {
        // A pointer to a C enum has a bare pointer ABI.  The underlying type is
        // not needed for a pointer, so a forward-declared enum stays usable here.
        return types_.registerNamedType(type.name, types::TypeKind::Enum, types_.currentModule());
    }
    return lowerForeignType(type);
}

types::TypeId HirLowerModern::typeOfExpr(frontend::ExprId id) {
    if (!id || current_types_ == nullptr)
        return types::kErrorType;
    const auto *type = current_types_->exprTypes.get(id.value);
    if (type == nullptr)
        return types::kErrorType;
    const sema::modern::TypeId sema_type = substituteCurrentInstance(*type);
    return lowerType(sema_type);
}

types::TypeId HirLowerModern::typeOfLocal(frontend::LocalId id) {
    if (!id || current_types_ == nullptr)
        return types::kErrorType;
    const auto *type = current_types_->localTypes.get(id.value);
    if (type == nullptr)
        return types::kErrorType;
    const sema::modern::TypeId sema_type = substituteCurrentInstance(*type);
    return lowerType(sema_type);
}

sema::modern::TypeId HirLowerModern::semaTypeOfLocal(frontend::LocalId id) {
    if (!id || current_types_ == nullptr)
        return kInvalidTypeId;
    const auto *type = current_types_->localTypes.get(id.value);
    if (type == nullptr)
        return kInvalidTypeId;
    return substituteCurrentInstance(*type);
}

sema::modern::TypeId HirLowerModern::semaTypeOfExpr(frontend::ExprId id) {
    if (!id || current_types_ == nullptr)
        return kInvalidTypeId;
    const auto *sema_id_ptr = current_types_->exprTypes.get(id.value);
    if (!sema_id_ptr)
        return kInvalidTypeId;
    return substituteCurrentInstance(*sema_id_ptr);
}

types::TypeCanonicalId HirLowerModern::canonicalTypeId(types::TypeId type) const {
    const auto resolve_namespace = [this](std::string_view module_key) {
        return moduleNamespace(module_key, snapshot_.cacheKey());
    };
    return types::canonicalTypeId(types_, type, resolve_namespace);
}

uint32_t
HirLowerModern::runtimeTagForCanonicalType(const types::TypeCanonicalId &canonical_id) const {
    // Defer the tag: record the id and let `resolveCanonicalTags` assign every
    // requested id in one canonical-order batch once lowering is complete, so a
    // clean durable registry is independent of module compilation order. The
    // placeholder is patched into the opaque HIR nodes before codegen.
    canonical_id_requests_.push_back(canonical_id);
    return 0U;
}

void HirLowerModern::resolveCanonicalTags() {
    if (canonical_id_requests_.empty())
        return;

    std::vector<types::TypeCanonicalId> unique(canonical_id_requests_.begin(),
                                               canonical_id_requests_.end());
    std::sort(unique.begin(), unique.end(), cache::CanonicalIdLess{});
    unique.erase(std::unique(unique.begin(), unique.end()), unique.end());

    std::map<types::TypeCanonicalId, uint32_t, cache::CanonicalIdLess> assigned;
    if (cache_store_ != nullptr) {
        assigned = cache_store_->assignCanonicalIds(unique);
    } else {
        // No persistent store (unit tests / non-cached compilations): assign
        // session-local tags in the same canonical order so the result is still
        // order-independent. `canonicalTag` stores the id on first use.
        for (const auto &canonical_id : unique)
            assigned[canonical_id] = types_.canonicalTag(canonical_id, 0U);
    }

    for (const auto &[canonical_id, tag] : assigned)
        types_.setCanonicalTag(canonical_id, tag);

    // Patch every opaque HIR node that was lowered with a deferred tag.
    for (hir::HirExprId id = 0; id < hir_.exprCount(); ++id) {
        auto &expr = hir_.getExprMut(id);
        const auto tag_for = [&](const types::TypeCanonicalId &canonical_id) -> uint32_t {
            const auto it = assigned.find(canonical_id);
            return it != assigned.end() ? it->second : 0U;
        };
        if (auto *make = std::get_if<hir::HirMakeOpaque>(&expr)) {
            make->type_id = tag_for(make->canonical_id);
        } else if (auto *cast = std::get_if<hir::HirOpaqueCast>(&expr)) {
            cast->type_id = tag_for(cast->canonical_id);
        } else if (auto *check = std::get_if<hir::HirOpaqueCheck>(&expr)) {
            check->type_id = tag_for(check->canonical_id);
        }
    }
}

/// `x is null` lowers to a tag/pointer comparison; no dedicated HIR node is needed.

} // namespace modern
} // namespace zith::sema
