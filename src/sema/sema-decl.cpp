#include "sema/sema-modern-utils.hpp"
#include "sema/sema-modern.hpp"
#include "support/int-literal.hpp"
#include <algorithm>
#include <cstring>
#include <functional>
#include <limits>
#include <string>

namespace zith::sema::modern {

void PerModuleSema::registerPrimitiveTypes() {
    // Every primitive spelling has to be in the registry: `lowerTypeExpr` now rejects unknown type
    // names instead of inventing a permissive `Unknown` type that compares equal to everything.
    error_type   = type_table.internName("error", TypeKind::Error);
    invalid_type = type_table.internInvalid();
    null_type    = type_table.internName("null", TypeKind::Never);
    end_type     = type_table.lookupNamed("End");
    if (!end_type)
        end_type = type_table.findOrCreateNamed("End", TypeKind::Struct);
    if (type_table.struct_type(end_type) == nullptr) {
        // The canonical marker is a real zero-field struct so `End {}` is
        // constructible in any module without a user-level declaration.
        auto &fields = type_table.makeTypeStorage();
        auto &names  = type_table.makeStringStorage();
        end_type     = type_table.internStruct("End", fields, &names);
        type_table.registerNamed("End", end_type);
    }
    void_type = registerPrimitive("void", TypeKind::Void, 0, false);
    bool_type = registerPrimitive("bool", TypeKind::Bool, 0, false);
    char_type = registerPrimitive("char", TypeKind::Char, 0, false);

    struct IntSpelling {
        std::string_view name;
        uint8_t bits;
        bool isSigned;
    };
    static constexpr IntSpelling kIntegers[] = {
        {"i8", 8, true},     {"i16", 16, true},   {"i32", 32, true},    {"i64", 64, true},
        {"i128", 128, true}, {"isize", 64, true}, {"u8", 8, false},     {"u16", 16, false},
        {"u32", 32, false},  {"u64", 64, false},  {"u128", 128, false}, {"usize", 64, false},
    };
    for (const auto &spelling : kIntegers) {
        const TypeId id =
            registerPrimitive(spelling.name, TypeKind::Integer, spelling.bits, spelling.isSigned);
        if (spelling.name == "i32")
            i32_type = id;
        else if (spelling.name == "i64")
            i64_type = id;
    }
    f32_type    = registerPrimitive("f32", TypeKind::Float, 32, true);
    f64_type    = registerPrimitive("f64", TypeKind::Float, 64, true);
    opaque_type = type_table.internOpaque();
}
TypeId PerModuleSema::registerPrimitive(std::string_view name, TypeKind kind, uint8_t bits,
                                        bool is_signed) {
    // The TypeTable is shared by every module in the snapshot, so reuse an existing registration.
    if (const TypeId existing = type_table.lookupNamed(name))
        return existing;
    TypeId id;
    switch (kind) {
    case TypeKind::Integer:
        id = type_table.internInteger({bits, is_signed});
        break;
    case TypeKind::Float:
        id = type_table.internFloat({bits});
        break;
    default:
        id = type_table.internName(name, kind);
        break;
    }
    type_table.registerNamed(name, id);
    return id;
}
void PerModuleSema::registerNamedTypes() {
    for (const auto &decl : snapshot.declarations()) {
        switch (decl.kind) {
        case frontend::DeclKind::Struct:
            type_table.setDefiningModule(type_table.findOrCreateNamed(decl.name, TypeKind::Struct),
                                         module);
            break;
        case frontend::DeclKind::Enum:
            type_table.setDefiningModule(type_table.findOrCreateNamed(decl.name, TypeKind::Enum),
                                         module);
            break;
        case frontend::DeclKind::Union:
            type_table.setDefiningModule(type_table.findOrCreateNamed(decl.name, TypeKind::Union),
                                         module);
            break;
        case frontend::DeclKind::Trait:
        case frontend::DeclKind::Interface: {
            // Traits and interfaces must be real `EntryKind::Trait` types before
            // any method signature is lowered. A trait body pushes its nested
            // methods into the declaration list before the trait declaration
            // itself, so a receiver like `self: dyn Trait` or `self: lend dyn
            // Trait` is lowered while the trait name would otherwise still be a
            // placeholder `Name` entry. `dyn` target resolution then fails with
            // "'dyn' target must be a trait or interface". Reuse an already
            // interned real trait so a repeated pass does not mint a second id.
            const TypeId existing = type_table.lookupNamed(decl.name);
            const auto *existing_trait = type_table.trait(existing);
            const TypeId trait_id =
                decl.kind == frontend::DeclKind::Interface
                    ? ((existing && existing_trait != nullptr)
                           ? existing
                           : type_table.internInterface(decl.name))
                    : ((existing_trait != nullptr &&
                        existing_trait->declaration_id == decl.id.value)
                           ? existing
                           : type_table.internTrait(decl.name, decl.id.value, {}));
            type_table.registerNamed(decl.name, trait_id);
            type_table.setDefiningModule(trait_id, module);
            break;
        }
        case frontend::DeclKind::TypeAlias:
            type_table.setDefiningModule(type_table.findOrCreateNamed(decl.name, TypeKind::Alias),
                                         module);
            break;
        default:
            break;
        }
    }
}
void PerModuleSema::prepareImplementOwners() {
    for (const auto &record : snapshot.implementRecords()) {
        const frontend::TypeExprId id = record.ownerType;
        if (!id || id.value > snapshot.typeExpressions().size())
            continue;
        const auto &owner_expr = snapshot.typeExpressions()[id.value - 1U];
        // Named owners are registered by `registerNamedTypes`; composites are
        // interned here so `self` on primitive/optional/slice methods resolves.
        TypeId owner_type = kInvalidTypeId;
        if (owner_expr.kind == frontend::TypeExprKind::Name) {
            owner_type = type_table.lookupNamed(record.owner);
        } else {
            owner_type = lowerTypeExpr(id);
            type_table.registerNamed(record.owner, owner_type);
        }
        if (owner_type)
            implementOwnerTypes_[record.owner] = owner_type;
    }
}
void PerModuleSema::lowerDeclarationTypes() {
    // Unannotated top-level `const`/variable initializers are inferred after the
    // whole declaration list has its types lowered. Inferring them inline would
    // fail on a forward reference: a `const TABLE = [A, B]` that names a `state`
    // or `fn` declared later has no decl type yet, so the bare name resolves to
    // `unknown identifier` even though the binding exists. With an explicit
    // annotation the type comes from `lowerTypeExpr` and the initializer is
    // deferred to the coercion pass, which is why the annotated form always
    // worked. A module-level binding may reference any declaration, so the
    // initializer is typed once every declaration is known.
    std::vector<const frontend::Declaration *> deferred_initializers;
    // True when an initializer names a module declaration that is lowered later
    // in this loop, so the reference cannot be typed yet. Only those are
    // deferred; an initializer that references an already-lowered declaration
    // stays inline so a dependent enum discriminant can read its type.
    std::function<bool(frontend::ExprId, uint32_t, unsigned)> has_forward_reference =
        [&](frontend::ExprId id, uint32_t decl_index, unsigned guard) -> bool {
        if (!id || id.value > snapshot.expressions().size() || guard > 64U)
            return false;
        const auto &expr = snapshot.expressions()[id.value - 1U];
        if (expr.kind == frontend::ExprKind::Name) {
            const auto *resolved = findResolvedExpr(id);
            if (resolved != nullptr && resolved->declaration &&
                resolved->declaration.value > decl_index)
                return true;
        }
        for (const auto operand : expr.operands) {
            if (has_forward_reference(operand, decl_index, guard + 1U))
                return true;
        }
        return false;
    };
    for (const auto &decl : snapshot.declarations()) {
        currentDeclId_       = decl.id.value;
        currentFunctionKind_ = decl.kind == frontend::DeclKind::Function
                                   ? decl.functionKind
                                   : frontend::FunctionKind::Standard;
        if (!decl.genericParams.empty()) {
            std::vector<GenericBinding> bindings;
            bindings.reserve(decl.genericParams.size());
            for (size_t i = 0; i < decl.genericParams.size(); ++i) {
                TypeId param_type =
                    type_table.internGenericParam(decl.id.value, static_cast<uint32_t>(i));
                GenericBinding binding;
                binding.name = decl.genericParams[i].name;
                binding.type = param_type;
                bindings.push_back(std::move(binding));
            }
            // Install the full name->GenericParam table before lowering bounds,
            // so a bound like `T: Foo` can resolve `T` if it appears in its own
            // constraint expression (e.g. a constrained generic alias).
            genericParams_[decl.id.value] = bindings;
            // Methods inside `implement Owner<T>` inherit the owner's generic
            // parameter names. Reuse the owner's GenericParam TypeId so fields of
            // `Owner<T>` and the method's own `T` signatures unify before the
            // monomorphization pass substitutes the concrete arguments.
            const auto findOwnerDecl = [&]() -> const frontend::Declaration * {
                for (const auto &owner_decl : snapshot.declarations()) {
                    if (owner_decl.name != decl.ownerName || owner_decl.genericParams.empty())
                        continue;
                    if (owner_decl.kind != frontend::DeclKind::Struct &&
                        owner_decl.kind != frontend::DeclKind::TypeAlias &&
                        owner_decl.kind != frontend::DeclKind::Enum &&
                        owner_decl.kind != frontend::DeclKind::Union &&
                        owner_decl.kind != frontend::DeclKind::Trait)
                        continue;
                    return &owner_decl;
                }
                return nullptr;
            };
            if (!decl.ownerName.empty()) {
                const auto *owner_decl = findOwnerDecl();
                if (owner_decl != nullptr) {
                    for (size_t index = 0; index < owner_decl->genericParams.size(); ++index) {
                        for (auto &binding : bindings) {
                            if (binding.name == owner_decl->genericParams[index].name) {
                                binding.type = type_table.internGenericParam(
                                    owner_decl->id.value, static_cast<uint32_t>(index));
                                binding.bounds.clear();
                            }
                        }
                    }
                }
            }
            for (size_t i = 0; i < bindings.size(); ++i) {
                for (const auto constraint : decl.genericParams[i].constraints) {
                    const TypeId bound = lowerTypeExpr(constraint);
                    if (bound)
                        bindings[i].bounds.push_back(bound);
                }
                if (!decl.ownerName.empty()) {
                    const auto *owner_decl = findOwnerDecl();
                    if (owner_decl != nullptr) {
                        for (size_t index = 0; index < owner_decl->genericParams.size(); ++index) {
                            if (bindings[i].name == owner_decl->genericParams[index].name) {
                                for (const auto constraint :
                                     owner_decl->genericParams[index].constraints) {
                                    const TypeId bound = lowerTypeExpr(constraint);
                                    if (bound)
                                        bindings[i].bounds.push_back(bound);
                                }
                            }
                        }
                    }
                }
            }
            genericParams_[decl.id.value] = std::move(bindings);
        }
        switch (decl.kind) {
        case frontend::DeclKind::Function: {
            auto &params_storage = type_table.makeTypeStorage();
            bool is_method       = !decl.ownerName.empty();
            TypeId owner_type    = kInvalidTypeId;
            if (is_method) {
                owner_type = ownerTypeFromName(decl.ownerName);
                if (!owner_type) {
                    report(decl.span, "owner type '" + decl.ownerName + "' is not defined",
                           diagnostics::err::UndefinedIdent);
                }
            }
            for (size_t i = 0; i < decl.parameters.size(); ++i) {
                const auto &param = decl.parameters[i];
                TypeId ptype      = lowerTypeExpr(param.type);
                if (!ptype)
                    ptype = error_type;
                // A first parameter named 'self' with no explicit type in a
                // method gets the owner pointer type implicitly.
                if (is_method && i == 0 && param.name == "self" && owner_type) {
                    if (!decl.parameters.front().type) {
                        // `self` (without a type) is shorthand for `*Owner`,
                        // except a pointer owner such as `*char` is already a
                        // pointer and therefore receives itself by value.
                        ptype = type_table.kindOf(type_table.stripQualifiers(owner_type)) ==
                                        TypeKind::Pointer
                                    ? owner_type
                                    : type_table.internPointer(owner_type);
                    } else {
                        ptype = methodSelfParamType(param);
                    }
                } else {
                    ptype = borrowParamType(param);
                }
                setLocalType(param.id, ptype);
                params_storage.push(ptype);
            }
            // Methods without a declared receiver parameter are static in this
            // compiler. They keep the exact parameter list they were written
            // with, so `Type.foo()` resolves to a zero-parameter signature.
            // Only an actual `self` parameter receives the owner pointer type.
            TypeId result = lowerTypeExpr(decl.declaredType);
            if (!result) {
                const bool inferred_return =
                    decl.body && !decl.isExtern &&
                    decl.functionKind != frontend::FunctionKind::State &&
                    decl.functionKind != frontend::FunctionKind::Const &&
                    decl.functionKind != frontend::FunctionKind::Extern;
                result = inferred_return ? error_type : void_type;
            }
            TypeId fn_type = type_table.internFunction(params_storage, result);
            setDeclType(decl.id, fn_type);
            break;
        }
        case frontend::DeclKind::Variable: {
            TypeId vtype = lowerTypeExpr(decl.declaredType);
            if (!vtype) {
                // Defer the unannotated case only when the initializer names a
                // declaration lowered later, so a forward reference resolves
                // once every declaration type is known.
                if (decl.initializer &&
                    has_forward_reference(decl.initializer, decl.id.value, 0U)) {
                    deferred_initializers.push_back(&decl);
                    break;
                }
                vtype = decl.initializer ? inferExpr(decl.initializer) : error_type;
            }
            setDeclType(decl.id, vtype);
            break;
        }
        case frontend::DeclKind::TypeAlias: {
            TypeId target = lowerTypeExpr(decl.declaredType);
            if (target) {
                TypeId alias = decl.isNominalType ? type_table.internNominal(decl.name, target)
                                                  : type_table.internAlias(target);
                setDeclType(decl.id, alias);
                type_table.registerNamed(decl.name, alias);
            }
            break;
        }
        case frontend::DeclKind::Struct: {
            auto &fields     = type_table.makeTypeStorage();
            auto &fld_names  = type_table.makeStringStorage();
            auto &field_meta = type_table.makeFieldMetaStorage();
            // Intern each field's name (as arena string_view) and type
            for (const auto &param : decl.parameters) {
                TypeId ftype = lowerTypeExpr(param.type);
                if (!ftype)
                    ftype = error_type;
                // A `void` (or `never`) field gives the struct no layout: LLVM
                // has no size or alignment for `void`, so laying the aggregate
                // out loops forever in `getTypeAllocSize`. Reject it here like a
                // `void` union member instead of reaching codegen.
                if (ftype != error_type) {
                    const TypeKind field_kind = type_table.kindOf(resolve(ftype));
                    if (field_kind == TypeKind::Void || field_kind == TypeKind::Never) {
                        report(param.span,
                               "struct field cannot be '" +
                                   std::string(field_kind == TypeKind::Void ? "void" : "never") +
                                   "'",
                               diagnostics::err::TypeMismatch);
                        ftype = error_type;
                    }
                }
                fields.push(ftype);
                field_meta.push(FieldMeta{param.visibility, param.modDepth, module});
                // Store name in a stable arena allocation
                char *buf = static_cast<char *>(arena.alloc(param.name.size(), 1));
                std::memcpy(buf, param.name.data(), param.name.size());
                fld_names.push(std::string_view(buf, param.name.size()));
            }
            TypeId st = type_table.internStruct(decl.name, fields, &fld_names, &field_meta,
                                                nullptr, requestedStructAlignment(decl),
                                                decl.isComponent);
            setDeclType(decl.id, st);
            // `internStruct` returns a fresh id; it never reuses the
            // placeholder `registerNamedTypes` may have created for this name.
            // Stamp this module on the fresh id *before* it overwrites the
            // registry entry, or the placeholder's module (the first module that
            // declared the homonym) is the one that sticks.
            type_table.setDefiningModule(st, module);
            type_table.registerNamed(decl.name, st);
            break;
        }
        case frontend::DeclKind::Enum: {
            // Underlying type defaults to i32 when the declaration writes no `: T`.
            TypeId underlying = decl.declaredType ? lowerTypeExpr(decl.declaredType) : i32_type;
            if (!underlying)
                underlying = i32_type;
            if (type_table.kindOf(resolve(underlying)) != TypeKind::Integer) {
                report(decl.span, "enum underlying type must be an integer type",
                       diagnostics::err::TypeMismatch);
                underlying = i32_type;
            }
            auto &variant_names = type_table.makeStringStorage();
            auto &discriminants = type_table.makeDiscStorage();
            int64_t next_value  = 0;
            std::function<bool(frontend::ExprId, std::int64_t &, unsigned)> evaluate =
                [&](frontend::ExprId id, std::int64_t &out, unsigned guard) -> bool {
                if (!id || id.value > snapshot.expressions().size() || guard > 64U)
                    return false;
                const auto &expr = snapshot.expressions()[id.value - 1U];
                switch (expr.kind) {
                case frontend::ExprKind::Literal:
                    return looksInteger(expr.text) &&
                           support::parseIntegerLiteral(expr.text, out) ==
                               support::IntLiteralStatus::Ok;
                case frontend::ExprKind::Unary: {
                    if (expr.operands.empty() || (expr.text != "-" && expr.text != "~"))
                        return false;
                    std::int64_t operand = 0;
                    if (!evaluate(expr.operands[0], operand, guard + 1U))
                        return false;
                    if (expr.text == "-" && operand == std::numeric_limits<std::int64_t>::min())
                        return false;
                    out = expr.text == "-" ? -operand : ~operand;
                    return true;
                }
                case frontend::ExprKind::Binary: {
                    if (expr.operands.size() < 2U)
                        return false;
                    std::int64_t left  = 0;
                    std::int64_t right = 0;
                    if (!evaluate(expr.operands[0], left, guard + 1U) ||
                        !evaluate(expr.operands[1], right, guard + 1U))
                        return false;
                    const bool division = expr.text == "/" || expr.text == "%";
                    const bool shift    = expr.text == "<<" || expr.text == ">>";
                    if (division &&
                        (right == 0 ||
                         (left == std::numeric_limits<std::int64_t>::min() && right == -1)))
                        return false;
                    if (shift && (right < 0 || right >= 64))
                        return false;
                    const std::int64_t min = std::numeric_limits<std::int64_t>::min();
                    const std::int64_t max = std::numeric_limits<std::int64_t>::max();

                    if (expr.text == "+") {
                        if (right > 0 && left > max - right)
                            return false;
                        if (right < 0 && left < min - right)
                            return false;
                        out = left + right;
                        return true;
                    }
                    if (expr.text == "-") {
                        if (right < 0 && left > max + right)
                            return false;
                        if (right > 0 && left < min + right)
                            return false;
                        out = left - right;
                        return true;
                    }
                    if (expr.text == "*") {
                        if (right == 0) {
                            out = 0;
                            return true;
                        }
                        const auto magnitude = [](std::int64_t value) {
                            return value < 0 ? static_cast<std::uint64_t>(-(value + 1)) + 1U
                                             : static_cast<std::uint64_t>(value);
                        };
                        const std::uint64_t left_mag  = magnitude(left);
                        const std::uint64_t right_mag = magnitude(right);
                        const std::uint64_t limit     = ((left < 0) == (right < 0))
                                                            ? static_cast<std::uint64_t>(max)
                                                            : (std::uint64_t{1} << 63U);
                        if (left_mag > limit / right_mag)
                            return false;
                        const std::uint64_t product = left_mag * right_mag;
                        if ((left < 0) == (right < 0)) {
                            out = static_cast<std::int64_t>(product);
                        } else {
                            out = product == (std::uint64_t{1} << 63U)
                                      ? min
                                      : -static_cast<std::int64_t>(product);
                        }
                        return true;
                    }
                    if (expr.text == "/" || expr.text == "%") {
                        out = expr.text == "/" ? left / right : left % right;
                        return true;
                    }
                    if (expr.text == "&.") {
                        out = static_cast<std::int64_t>(static_cast<std::uint64_t>(left) &
                                                        static_cast<std::uint64_t>(right));
                        return true;
                    }
                    if (expr.text == "|.") {
                        out = static_cast<std::int64_t>(static_cast<std::uint64_t>(left) |
                                                        static_cast<std::uint64_t>(right));
                        return true;
                    }
                    if (expr.text == "^.") {
                        out = static_cast<std::int64_t>(static_cast<std::uint64_t>(left) ^
                                                        static_cast<std::uint64_t>(right));
                        return true;
                    }
                    if (expr.text == "<<") {
                        if (right < 0 || right >= 63)
                            return false;
                        const std::uint64_t shifted =
                            static_cast<std::uint64_t>(static_cast<std::int64_t>(left))
                            << static_cast<unsigned>(right);
                        if (shifted > static_cast<std::uint64_t>(max))
                            return false;
                        out = static_cast<std::int64_t>(shifted);
                        return true;
                    }
                    if (expr.text == ">>") {
                        out = left >> static_cast<unsigned>(right);
                        return true;
                    }
                    if (expr.text == "==" || expr.text == "!=" || expr.text == "<" ||
                        expr.text == "<=" || expr.text == ">" || expr.text == ">=") {
                        out = expr.text == "=="   ? (left == right)
                              : expr.text == "!=" ? (left != right)
                              : expr.text == "<"  ? (left < right)
                              : expr.text == "<=" ? (left <= right)
                              : expr.text == ">"  ? (left > right)
                                                  : (left >= right);
                        return true;
                    }
                    return false;
                }
                case frontend::ExprKind::Name: {
                    for (size_t i = 0; i < variant_names.size(); ++i) {
                        if (variant_names[i] == expr.text) {
                            out = discriminants[i];
                            return true;
                        }
                    }
                    const auto *resolved = findResolvedExpr(id);
                    if (resolved == nullptr ||
                        resolved->bindingKind != frontend::BindingKind::Const)
                        return false;
                    const TypeId const_type = typeOfResolvedName(id);
                    if (!const_type ||
                        type_table.integer(type_table.stripQualifiers(const_type)) == nullptr)
                        return false;
                    if (resolved->declaration &&
                        resolved->declaration.value <= snapshot.declarations().size()) {
                        const auto &const_decl =
                            snapshot.declarations()[resolved->declaration.value - 1U];
                        return evaluate(const_decl.initializer, out, guard + 1U);
                    }
                    for (const auto &statement : snapshot.statements()) {
                        if (statement.kind == frontend::StmtKind::Binding &&
                            statement.binding.id == resolved->local)
                            return evaluate(statement.binding.initializer, out, guard + 1U);
                    }
                    return false;
                }
                case frontend::ExprKind::Field: {
                    if (expr.operands.empty())
                        return false;
                    const auto *base = findResolvedExpr(expr.operands[0]);
                    if (base == nullptr || base->declaration != decl.id ||
                        base->declKind != frontend::DeclKind::Enum)
                        return false;
                    for (size_t i = 0; i < variant_names.size(); ++i) {
                        if (variant_names[i] == expr.text) {
                            out = discriminants[i];
                            return true;
                        }
                    }
                    return false;
                }
                default:
                    return false;
                }
            };
            for (const auto &variant : decl.parameters) {
                for (const auto &existing : variant_names) {
                    if (existing == variant.name) {
                        report(variant.span, "duplicate enum variant '" + variant.name + "'",
                               diagnostics::err::DuplicateDecl);
                        break;
                    }
                }
                if (variant.defaultValue) {
                    std::int64_t disc = 0;
                    if (evaluate(variant.defaultValue, disc, 0U)) {
                        const auto *int_type =
                            type_table.integer(type_table.stripQualifiers(underlying));
                        const bool fits_signed = [&]() {
                            if (!int_type || !int_type->isSigned || int_type->bits >= 64)
                                return true;
                            const std::int64_t max = (std::int64_t{1} << (int_type->bits - 1U)) - 1;
                            const std::int64_t min = -max - 1;
                            return disc >= min && disc <= max;
                        }();
                        const bool fits_unsigned = [&]() {
                            if (!int_type || int_type->isSigned)
                                return true;
                            if (disc < 0)
                                return false;
                            if (int_type->bits >= 64)
                                return true;
                            const std::uint64_t max = (std::uint64_t{1} << int_type->bits) - 1U;
                            return static_cast<std::uint64_t>(disc) <= max;
                        }();
                        if (!fits_signed || !fits_unsigned) {
                            report(variant.span,
                                   "enum variant discriminant does not fit its underlying type '" +
                                       type_table.typeToString(underlying) + "'",
                                   diagnostics::err::TypeMismatch);
                        }
                        next_value = disc;
                    } else {
                        report(variant.span,
                               "enum variant discriminant must be a constant integer expression",
                               diagnostics::err::TypeMismatch);
                    }
                }
                // Store name in a stable arena allocation.
                char *buf = static_cast<char *>(arena.alloc(variant.name.size(), 1));
                std::memcpy(buf, variant.name.data(), variant.name.size());
                variant_names.push(std::string_view(buf, variant.name.size()));
                discriminants.push(next_value++);
            }
            TypeId et = type_table.internEnum(decl.name, underlying, variant_names, discriminants);
            setDeclType(decl.id, et);
            // `internEnum` mints a fresh id; the placeholder that
            // `registerNamedTypes` created carries this module, but the fresh id
            // does not. Stamp it before it overwrites the registry entry, or an
            // imported enum is left module-less and a `Result<T, E>` reified in
            // the importing module resolves `E` to a different id than the
            // member the union was built from (ADR-0066 D6).
            type_table.setDefiningModule(et, module);
            type_table.registerNamed(decl.name, et);
            break;
        }
        case frontend::DeclKind::Union: {
            auto &members = type_table.makeTypeStorage();
            for (const auto &member_param : decl.parameters) {
                TypeId member = lowerTypeExpr(member_param.type);
                if (!member || member == error_type || member == invalid_type) {
                    report(member_param.span, "union member must be a concrete type",
                           diagnostics::err::TypeMismatch);
                    continue;
                }
                const TypeId resolved_member = resolve(member);
                if (type_table.kindOf(resolved_member) == TypeKind::Void) {
                    report(member_param.span, "union member cannot be 'void'",
                           diagnostics::err::TypeMismatch);
                    continue;
                }
                if (type_table.kindOf(resolved_member) == TypeKind::Unknown) {
                    report(member_param.span, "union member must not be an unknown type",
                           diagnostics::err::TypeMismatch);
                    continue;
                }
                members.push(member);
            }
            TypeId ut = type_table.internUnion(decl.name, members, !decl.isRawUnion);
            setDeclType(decl.id, ut);
            // Same as the enum case: stamp the fresh union id with its module
            // before it overwrites the registry entry, so a homonym union from
            // another module keeps a distinct identity and an imported union is
            // not left module-less (ADR-0066 D6).
            type_table.setDefiningModule(ut, module);
            type_table.registerNamed(decl.name, ut);
            break;
        }
        case frontend::DeclKind::Trait: {
            // `registerNamedTypes` already interned the real trait entry so
            // method receivers could resolve `dyn Trait`. Reuse it instead of
            // minting a second trait id under the same name.
            const TypeId registered = type_table.lookupNamed(decl.name);
            TypeId tt               = (registered && type_table.trait(registered) != nullptr)
                                          ? registered
                                          : type_table.internTrait(decl.name);
            setDeclType(decl.id, tt);
            type_table.registerNamed(decl.name, tt);
            break;
        }
        case frontend::DeclKind::Interface: {
            const TypeId registered = type_table.lookupNamed(decl.name);
            TypeId it               = (registered && type_table.trait(registered) != nullptr)
                                          ? registered
                                          : type_table.internInterface(decl.name);
            setDeclType(decl.id, it);
            type_table.registerNamed(decl.name, it);
            break;
        }
        default:
            break;
        }
    }
    // Every declaration type is now lowered, so a deferred initializer can see
    // a `state`/`fn` declared anywhere in the module. The first declaration that
    // introduced each name wins for a bare reference, so infer in source order.
    for (const frontend::Declaration *decl : deferred_initializers) {
        currentDeclId_       = decl->id.value;
        currentFunctionKind_ = frontend::FunctionKind::Standard;
        setDeclType(decl->id, inferExpr(decl->initializer));
    }
    checkComponentDeclarations();
}

bool PerModuleSema::isComponentFieldType(const TypeId type, const bool allow_generic_params,
                                        std::vector<TypeId> &active_types) const {
    if (!type)
        return false;

    const TypeKind original_kind = type_table.kindOf(type_table.canonical(type));
    if (original_kind == TypeKind::Qualified)
        return false;

    const TypeId resolved = type_table.stripQualifiers(type);
    switch (type_table.kindOf(resolved)) {
    case TypeKind::Bool:
    case TypeKind::Char:
    case TypeKind::Integer:
    case TypeKind::Float:
        return true;
    case TypeKind::Enum: {
        const auto *enum_type = type_table.enum_type(resolved);
        return enum_type != nullptr &&
               type_table.kindOf(type_table.stripQualifiers(enum_type->underlying)) ==
                   TypeKind::Integer;
    }
    case TypeKind::Array: {
        const auto *array_type = type_table.array(resolved);
        return array_type != nullptr &&
               isComponentFieldType(array_type->element, allow_generic_params, active_types);
    }
    case TypeKind::Slice: {
        const auto *slice_type = type_table.slice(resolved);
        return slice_type != nullptr &&
               isComponentFieldType(slice_type->element, allow_generic_params, active_types);
    }
    case TypeKind::Struct: {
        const auto *struct_type = type_table.struct_type(resolved);
        if (struct_type == nullptr || !struct_type->isComponent ||
            std::find(active_types.begin(), active_types.end(), resolved) != active_types.end())
            return false;

        active_types.push_back(resolved);
        for (const TypeId field_type : struct_type->fields) {
            if (!isComponentFieldType(field_type, allow_generic_params, active_types)) {
                active_types.pop_back();
                return false;
            }
        }
        active_types.pop_back();
        return true;
    }
    case TypeKind::GenericParam:
        return allow_generic_params;
    default:
        return false;
    }
}

void PerModuleSema::checkComponentFields(const frontend::Declaration &decl, const TypeId type,
                                         const bool allow_generic_params) {
    const TypeId resolved_type = type_table.stripQualifiers(type);
    const auto *struct_type    = type_table.struct_type(resolved_type);
    if (struct_type == nullptr || !struct_type->isComponent)
        return;

    const size_t field_count = std::min(decl.parameters.size(), struct_type->fields.size());
    for (size_t index = 0; index < field_count; ++index) {
        std::vector<TypeId> active_types{type_table.stripQualifiers(type)};
        if (isComponentFieldType(struct_type->fields[index], allow_generic_params, active_types))
            continue;
        if (type_table.kindOf(type_table.stripQualifiers(struct_type->fields[index])) ==
            TypeKind::Error)
            continue;
        std::string diagnostic_key(struct_type->name);
        diagnostic_key += "#";
        diagnostic_key += std::to_string(index);
        if (!reportedComponentFieldErrors_.insert(std::move(diagnostic_key)))
            continue;
        const auto &field = decl.parameters[index];
        report(field.span,
               "component field '" + field.name + "' has type '" +
                   type_table.typeToString(struct_type->fields[index]) +
                   "'; expected a primitive, component, array, or slice of these",
               diagnostics::err::TypeMismatch);
    }
}

void PerModuleSema::checkComponentDeclarations() {
    for (const auto &decl : snapshot.declarations()) {
        if (decl.kind != frontend::DeclKind::Struct || !decl.isComponent)
            continue;
        if (decl.declaredType) {
            report(decl.span, "component '" + decl.name + "' cannot declare a base type or trait",
                   diagnostics::err::TypeMismatch);
        }
        checkComponentFields(decl, typeOfDecl(decl.id),
                             !decl.genericParams.empty());
    }
}

bool PerModuleSema::isPureComponentMethodExpr(const frontend::ExprId id,
                                              const frontend::Declaration &method) const {
    if (!id || id.value > snapshot.expressions().size())
        return false;

    const auto &expression = snapshot.expressions()[id.value - 1U];

    switch (expression.kind) {
    case frontend::ExprKind::Literal:
        return true;
    case frontend::ExprKind::Name:
        return std::any_of(method.parameters.begin(), method.parameters.end(),
                           [&](const frontend::Parameter &parameter) {
                               return parameter.name == expression.text;
                           });
    case frontend::ExprKind::Unary:
        return (expression.text == "+" || expression.text == "-") &&
               expression.operands.size() == 1U &&
               isPureComponentMethodExpr(expression.operands[0], method);
    case frontend::ExprKind::Binary: {
        const bool arithmetic = expression.text == "+" || expression.text == "-" ||
                                expression.text == "*" || expression.text == "/" ||
                                expression.text == "%";
        const bool comparison = expression.text == "==" || expression.text == "!=" ||
                                expression.text == "<" || expression.text == "<=" ||
                                expression.text == ">" || expression.text == ">=";
        return (arithmetic || comparison) && expression.operands.size() == 2U &&
               isPureComponentMethodExpr(expression.operands[0], method) &&
               isPureComponentMethodExpr(expression.operands[1], method);
    }
    case frontend::ExprKind::Field:
    case frontend::ExprKind::Arrow:
        return expression.operands.size() == 1U &&
               isPureComponentMethodExpr(expression.operands[0], method);
    case frontend::ExprKind::Return:
        return expression.operands.size() == 1U &&
               isPureComponentMethodExpr(expression.operands[0], method);
    case frontend::ExprKind::Block:
        for (const frontend::StmtId statement_id : expression.statements) {
            if (!statement_id || statement_id.value > snapshot.statements().size())
                return false;
            const auto &statement = snapshot.statements()[statement_id.value - 1U];
            if ((statement.kind != frontend::StmtKind::Expression &&
                 statement.kind != frontend::StmtKind::Return) ||
                !statement.expression || !isPureComponentMethodExpr(statement.expression, method))
                return false;
        }
        return std::all_of(expression.operands.begin(), expression.operands.end(),
                           [&](const frontend::ExprId operand) {
                               return isPureComponentMethodExpr(operand, method);
                           });
    default:
        return false;
    }
}

void PerModuleSema::checkComponentMethods() {
    for (const auto &component : snapshot.declarations()) {
        if (component.kind != frontend::DeclKind::Struct || !component.isComponent)
            continue;

        for (const frontend::DeclId method_id : component.methodDeclarations) {
            if (!method_id || method_id.value > snapshot.declarations().size())
                continue;
            const auto &method = snapshot.declarations()[method_id.value - 1U];
            if (method.kind != frontend::DeclKind::Function)
                continue;

            if (!method.body) {
                report(method.span, "component methods must be defined inline",
                       diagnostics::err::TypeMismatch);
                continue;
            }

            const auto *function_type = type_table.function(typeOfDecl(method.id));
            if (function_type != nullptr && type_table.kindOf(type_table.stripQualifiers(
                                                function_type->result)) == TypeKind::Void) {
                report(method.span, "component methods must return a value",
                       diagnostics::err::TypeMismatch);
            }

            if (!isPureComponentMethodExpr(method.body, method)) {
                report(method.span,
                       "component method bodies may only use literals, parameters, arithmetic, "
                       "comparisons, and field access",
                       diagnostics::err::TypeMismatch);
            }
        }
    }
}

void PerModuleSema::checkImplementBlocks() {
    // Group methods by owner and concrete trait application so an empty block
    // is still checked for duplicate implementation and missing requirements.
    struct ImplGroup {
        TypeId ownerType = kInvalidTypeId;
        std::string ownerName;
        const frontend::Declaration *trait = nullptr;
        TypeId traitType                   = kInvalidTypeId;
        std::vector<TypeId> traitArguments;
        std::vector<const frontend::Declaration *> methods;
        frontend::TextSpan span;
        std::vector<frontend::TextSpan> spans;
    };
    std::vector<ImplGroup> groups;
    const auto sameArguments = [&](const std::vector<TypeId> &left,
                                   const std::vector<TypeId> &right) {
        if (left.size() != right.size())
            return false;
        for (size_t index = 0; index < left.size(); ++index) {
            if (!sameType(left[index], right[index]))
                return false;
        }
        return true;
    };
    const auto lowerTraitArguments = [&](const std::vector<frontend::TypeExprId> &arguments,
                                         uint32_t owner_decl_id) {
        std::vector<TypeId> lowered;
        lowered.reserve(arguments.size());
        const uint32_t previous_decl_id = currentDeclId_;
        if (owner_decl_id != 0U && owner_decl_id <= snapshot.declarations().size())
            currentDeclId_ = owner_decl_id;
        for (const auto argument : arguments)
            lowered.push_back(lowerTypeExpr(argument));
        currentDeclId_ = previous_decl_id;
        return lowered;
    };

    for (const auto &record : snapshot.implementRecords()) {
        const frontend::Declaration *trait = nullptr;
        if (record.traitDeclaration &&
            record.traitDeclaration.value <= snapshot.declarations().size()) {
            const auto &decl = snapshot.declarations()[record.traitDeclaration.value - 1U];
            if (decl.name == record.traitName && decl.kind == frontend::DeclKind::Trait)
                trait = &decl;
        }
        if (trait == nullptr)
            trait = findDeclNamed(record.traitName, frontend::DeclKind::Trait, nullptr);
        if (trait == nullptr)
            trait = findDeclNamed(record.traitName, frontend::DeclKind::Interface);
        if (trait != nullptr && record.traitArguments.size() != trait->genericParams.size()) {
            report(record.span,
                   "wrong generic argument count for trait '" + record.traitName + "'",
                   diagnostics::err::GenericArity);
            continue;
        }

        // A forwarded trait argument such as `Owner<T> as Trait<T>` must
        // resolve T in the owner's generic scope, not whichever declaration
        // happened to be lowered immediately before implementation checks.
        const std::vector<TypeId> trait_arguments =
            lowerTraitArguments(record.traitArguments, record.ownerDeclaration.value);

        auto found = std::find_if(groups.begin(), groups.end(), [&](const ImplGroup &candidate) {
            return candidate.ownerName == record.owner && candidate.trait == trait &&
                   sameArguments(candidate.traitArguments, trait_arguments);
        });
        if (found == groups.end()) {
            ImplGroup group;
            group.span           = record.span;
            group.ownerName      = record.owner;
            group.ownerType      = ownerTypeFromName(record.owner);
            group.trait          = trait;
            group.traitArguments = trait_arguments;
            if (trait != nullptr) {
                group.traitType =
                    type_table.internTrait(trait->name, trait->id.value, trait_arguments);
            }
            groups.push_back(std::move(group));
            found = std::prev(groups.end());
        }
        found->spans.push_back(record.span);
    }
    // Attach each method to the exact application written on its implement block.
    for (const auto &decl : snapshot.declarations()) {
        if (decl.kind != frontend::DeclKind::Function || decl.traitName.empty())
            continue;
        uint32_t owner_decl_id = 0U;
        for (const auto &candidate : snapshot.declarations()) {
            if (candidate.name == decl.ownerName && !candidate.genericParams.empty() &&
                (candidate.kind == frontend::DeclKind::Struct ||
                 candidate.kind == frontend::DeclKind::Enum ||
                 candidate.kind == frontend::DeclKind::Union ||
                 candidate.kind == frontend::DeclKind::TypeAlias)) {
                owner_decl_id = candidate.id.value;
                break;
            }
        }
        const std::vector<TypeId> method_trait_arguments =
            lowerTraitArguments(decl.traitApplicationArguments, owner_decl_id);
        for (auto &group : groups) {
            if (group.trait == nullptr || decl.ownerName != group.ownerName ||
                decl.traitName != group.trait->name ||
                !sameArguments(method_trait_arguments, group.traitArguments)) {
                continue;
            }
            group.methods.push_back(&decl);
        }
    }

    for (auto &group : groups) {
        // Implement blocks belong to the module that declares them. Imported
        // modules also re-list implement records through their own types; the
        // defining module already validated the signatures, so revalidating
        // them from a consumer would needlessly import-require the same trait
        // and can reject a valid primitive/slice owner.
        if (group.ownerName.empty())
            continue;
        if (group.trait == nullptr) {
            report(group.span, "type after 'as'/'for' is not a declared trait or interface",
                   diagnostics::err::NotATrait);
            continue;
        }
        bool local_trait_decl = false;
        bool local_owner_decl = false;
        for (const auto &decl : snapshot.declarations()) {
            if (decl.kind == frontend::DeclKind::Trait && decl.name == group.trait->name)
                local_trait_decl = true;
            if (decl.kind == frontend::DeclKind::Struct || decl.kind == frontend::DeclKind::Enum ||
                decl.kind == frontend::DeclKind::Union) {
                if (decl.name == group.ownerName)
                    local_owner_decl = true;
            }
        }
        if (!local_trait_decl && !local_owner_decl)
            continue;
        if (!group.ownerType) {
            report(group.span, "owner type '" + group.ownerName + "' is not defined",
                   diagnostics::err::UndefinedIdent);
            continue;
        }
        if (group.spans.size() > 1U) {
            report(group.spans[1],
                   "duplicate implementation of trait '" + group.trait->name + "' for type '" +
                       group.ownerName + "'",
                   diagnostics::err::DuplicateImplementation);
            continue;
        }
        if (group.trait->kind == frontend::DeclKind::Interface) {
            report(group.span, "interfaces are structural and cannot be implemented explicitly",
                   diagnostics::err::InterfaceMethodNotAllowed);
            continue;
        }

        const TypeId owner_type = type_table.canonical(group.ownerType);
        const TypeId trait_type = group.traitType;
        if (!owner_type || !trait_type)
            continue;
        const auto *component =
            type_table.struct_type(type_table.stripQualifiers(owner_type));
        if (component != nullptr && component->isComponent) {
            report(group.span, "components cannot implement traits",
                   diagnostics::err::TypeMismatch);
            continue;
        }
        type_table.conformanceTable().registerConformance(owner_type, trait_type);
        // Validate every trait requirement without a default against the impl.
        for (const auto &requirement : snapshot.declarations()) {
            if (requirement.kind != frontend::DeclKind::Function ||
                requirement.ownerName != group.trait->name)
                continue;
            if (requirement.body)
                continue;

            const frontend::Declaration *impl = nullptr;
            for (const auto *candidate : group.methods) {
                if (candidate->name != requirement.name)
                    continue;
                impl = candidate;
                break;
            }
            if (impl == nullptr) {
                report(group.span,
                       "trait '" + group.trait->name + "' requires method '" + requirement.name +
                           "' that is not implemented",
                       diagnostics::err::TraitRequirementMissing);
                continue;
            }

            // `impl` comes from this module's implement statement, so its
            // lowered signature lives in this module's typed map. Searching
            // other modules by declaration id is unsafe: ids restart per
            // module and can resolve to an unrelated method with the same id.
            PerModuleSema *impl_sema = this;
            const TypeId impl_fn =
                impl_sema != nullptr ? impl_sema->typeOfDecl(impl->id) : typeOfDecl(impl->id);
            const TypeId req_fn   = typeOfDecl(requirement.id);
            const auto *impl_type = type_table.function(impl_fn);
            const auto *req_type  = type_table.function(req_fn);
            if (impl_type == nullptr || req_type == nullptr)
                continue;

            const size_t impl_generic_count =
                impl->inheritsOwnerGenericParams ? 0U : impl->genericParams.size();
            const size_t req_generic_count =
                requirement.inheritsOwnerGenericParams ? 0U : requirement.genericParams.size();
            const auto same_method_type = [&](const auto &same, TypeId left,
                                              TypeId right) -> bool {
                const auto *left_qualified  = type_table.qualified(type_table.canonical(left));
                const auto *right_qualified = type_table.qualified(type_table.canonical(right));
                if (left_qualified != nullptr || right_qualified != nullptr) {
                    return left_qualified != nullptr && right_qualified != nullptr &&
                           left_qualified->ownership == right_qualified->ownership &&
                           left_qualified->isMut == right_qualified->isMut &&
                           same(same, left_qualified->inner, right_qualified->inner);
                }
                if (sameType(left, right))
                    return true;

                const TypeId left_resolved  = resolve(left);
                const TypeId right_resolved = resolve(right);
                const TypeKind left_kind    = type_table.kindOf(left_resolved);
                const TypeKind right_kind   = type_table.kindOf(right_resolved);
                if (left_kind != right_kind)
                    return false;
                if (left_kind == TypeKind::GenericParam) {
                    uint32_t left_decl = 0U;
                    uint32_t left_idx  = 0U;
                    uint32_t right_decl = 0U;
                    uint32_t right_idx  = 0U;
                    type_table.genericParamOrigin(left_resolved, &left_decl, &left_idx);
                    type_table.genericParamOrigin(right_resolved, &right_decl, &right_idx);
                    if (left_decl == impl->id.value && right_decl == requirement.id.value)
                        return left_idx == right_idx;
                    return false;
                }
                if (left_kind == TypeKind::Pointer) {
                    const auto *left_ptr  = type_table.pointer(left_resolved);
                    const auto *right_ptr = type_table.pointer(right_resolved);
                    return left_ptr != nullptr && right_ptr != nullptr &&
                           same(same, left_ptr->pointee, right_ptr->pointee);
                }
                if (left_kind == TypeKind::Optional) {
                    const auto *left_optional  = type_table.optional(left_resolved);
                    const auto *right_optional = type_table.optional(right_resolved);
                    return left_optional != nullptr && right_optional != nullptr &&
                           same(same, left_optional->inner, right_optional->inner);
                }
                if (left_kind == TypeKind::Array) {
                    const auto *left_array  = type_table.array(left_resolved);
                    const auto *right_array = type_table.array(right_resolved);
                    return left_array != nullptr && right_array != nullptr &&
                           left_array->size == right_array->size &&
                           same(same, left_array->element, right_array->element);
                }
                if (left_kind == TypeKind::Slice) {
                    const auto *left_slice  = type_table.slice(left_resolved);
                    const auto *right_slice = type_table.slice(right_resolved);
                    return left_slice != nullptr && right_slice != nullptr &&
                           same(same, left_slice->element, right_slice->element);
                }
                if (left_kind == TypeKind::Function || left_kind == TypeKind::State) {
                    const auto *left_fn  = type_table.function(left_resolved);
                    const auto *right_fn = type_table.function(right_resolved);
                    if (left_fn == nullptr || right_fn == nullptr ||
                        left_fn->params.size() != right_fn->params.size() ||
                        !same(same, left_fn->result, right_fn->result))
                        return false;
                    for (size_t index = 0; index < left_fn->params.size(); ++index) {
                        if (!same(same, left_fn->params[index], right_fn->params[index]))
                            return false;
                    }
                    return true;
                }
                if (left_kind == TypeKind::Trait) {
                    const auto *left_trait  = type_table.trait(left_resolved);
                    const auto *right_trait = type_table.trait(right_resolved);
                    if (left_trait == nullptr || right_trait == nullptr ||
                        left_trait->declaration_id != right_trait->declaration_id ||
                        left_trait->arguments.size() != right_trait->arguments.size())
                        return false;
                    for (size_t index = 0; index < left_trait->arguments.size(); ++index) {
                        if (!same(same, left_trait->arguments[index],
                                  right_trait->arguments[index]))
                            return false;
                    }
                    return true;
                }
                if (left_kind == TypeKind::Struct) {
                    const auto *left_struct  = type_table.struct_type(left_resolved);
                    const auto *right_struct = type_table.struct_type(right_resolved);
                    if (left_struct == nullptr || right_struct == nullptr ||
                        baseTypeName(left_struct->name) != baseTypeName(right_struct->name) ||
                        left_struct->args.size() != right_struct->args.size())
                        return false;
                    for (size_t index = 0; index < left_struct->args.size(); ++index) {
                        if (!same(same, left_struct->args[index], right_struct->args[index]))
                            return false;
                    }
                    return true;
                }
                return sameType(left_resolved, right_resolved);
            };

            bool matched = impl_generic_count == req_generic_count &&
                           same_method_type(same_method_type,
                                            substituteSelf(impl_type->result, owner_type,
                                                           trait_type),
                                            substituteSelf(req_type->result, owner_type,
                                                           trait_type));
            if (matched) {
                const auto *impl_bindings = genericParams_.get(impl->id.value);
                const auto *req_bindings  = genericParams_.get(requirement.id.value);
                for (size_t index = 0; index < impl_generic_count; ++index) {
                    const std::vector<TypeId> no_bounds;
                    const auto &impl_bounds =
                        impl_bindings != nullptr && index < impl_bindings->size()
                            ? (*impl_bindings)[index].bounds
                            : no_bounds;
                    const auto &req_bounds =
                        req_bindings != nullptr && index < req_bindings->size()
                            ? (*req_bindings)[index].bounds
                            : no_bounds;
                    for (const TypeId impl_bound : impl_bounds) {
                        const TypeId concrete_impl_bound =
                            substituteSelf(impl_bound, owner_type, trait_type);
                        const bool required = std::any_of(
                            req_bounds.begin(), req_bounds.end(), [&](TypeId req_bound) {
                                return same_method_type(
                                    same_method_type, concrete_impl_bound,
                                    substituteSelf(req_bound, owner_type, trait_type));
                            });
                        if (!required) {
                            matched = false;
                            break;
                        }
                    }
                    if (!matched)
                        break;
                }
            }
            if (matched) {
                // Trait requirements declare an implicit `*Self` receiver after
                // lowering. Implement methods may spell that receiver either as
                // an implicit `self` (which the type table turns into
                // `*Owner`) or as the owner value/slice itself; for a primitive
                // or slice owner both spellings are intentionally acceptable.
                size_t impl_index = 0;
                size_t req_index  = 0;
                if (impl_index < impl_type->params.size() && req_index < req_type->params.size()) {
                    const TypeId expected_first =
                        substituteSelf(req_type->params[0], owner_type, trait_type);
                    const TypeId expected_resolved = resolve(expected_first);
                    const auto *first_ptr          = type_table.pointer(expected_resolved);
                    const bool requirement_is_owner_ptr =
                        first_ptr != nullptr && sameType(resolve(first_ptr->pointee), owner_type);
                    // `self: dyn Trait` / `self: lend dyn Trait` lowers to the
                    // dyn fat pointer (with an optional borrow qualifier)
                    // rather than `*Self`. Dispatch already hands the method the
                    // original data pointer, so an implementation that names the
                    // concrete owner (`self`, `var self`, `lend Owner` or
                    // `*Owner`) still satisfies that receiver slot.
                    const TypeId expected_receiver =
                        first_ptr != nullptr ? resolve(first_ptr->pointee) : expected_resolved;
                    const bool requirement_is_dyn_receiver =
                        !requirement.parameters.empty() &&
                        requirement.parameters.front().name == "self" &&
                        type_table.kindOf(expected_receiver) == TypeKind::Dyn;
                    const TypeId impl_first =
                        substituteSelf(impl_type->params[0], owner_type, trait_type);
                    const auto *impl_first_ptr = type_table.pointer(resolve(impl_first));
                    const bool impl_first_is_owner =
                        sameType(impl_first, owner_type) ||
                        (impl_first_ptr != nullptr &&
                         sameType(resolve(impl_first_ptr->pointee), owner_type));
                    if ((requirement_is_owner_ptr || requirement_is_dyn_receiver) &&
                        impl_first_is_owner) {
                        ++impl_index;
                        ++req_index;
                    } else if (requirement_is_owner_ptr) {
                        ++req_index;
                    }
                }
                for (; impl_index < impl_type->params.size() && req_index < req_type->params.size();
                     ++impl_index, ++req_index) {
                    if (!same_method_type(
                            same_method_type,
                            substituteSelf(impl_type->params[impl_index], owner_type, trait_type),
                            substituteSelf(req_type->params[req_index], owner_type, trait_type))) {
                        matched = false;
                        break;
                    }
                }
                if (impl_index != impl_type->params.size() ||
                    (req_index != req_type->params.size() && req_type->params.size() != 0U))
                    matched = false;
            }
            if (!matched) {
                report(impl->span,
                       "method '" + impl->name + "' does not match trait '" + group.trait->name +
                           "' requirement signature",
                       diagnostics::err::TraitMethodSignatureMismatch);
            }
        }

        // Expose the trait's default methods as owner calls. The signature is
        // substituted with the concrete owner for `Self`; the declaration stays
        // the trait's so HIR can lower its body from the defining module.
        for (const auto &default_method : snapshot.declarations()) {
            if (default_method.kind != frontend::DeclKind::Function ||
                default_method.ownerName != group.trait->name)
                continue;
            if (!default_method.body)
                continue;
            const TypeId default_type = typeOfDecl(default_method.id);
            if (type_table.function(default_type) == nullptr)
                continue;
            (void)substituteSelf(default_type, owner_type, trait_type);
        }
    }
}
void PerModuleSema::checkStructFieldDefaults() {
    for (const auto &decl : snapshot.declarations()) {
        if (decl.kind != frontend::DeclKind::Struct)
            continue;
        const TypeId struct_type = type_table.lookupNamed(decl.name);
        if (!struct_type)
            continue;
        const auto *st = type_table.struct_type(resolve(struct_type));
        if (st == nullptr)
            continue;
        for (size_t index = 0; index < decl.parameters.size() && index < st->fields.size();
             ++index) {
            const auto default_id = decl.parameters[index].defaultValue;
            if (!default_id)
                continue;
            // A default on a field whose declared type is still an unresolved
            // generic parameter (`struct Box<t> { value: t = 0 }`) cannot be
            // checked against a concrete type here: the template declaration is
            // not an instance. The default is validated per instantiation when
            // it is substituted (`instantiateTemplateFromArgs`), so skip the
            // template-level check instead of reporting a spurious implicit
            // numeric conversion for `t = 0`.
            if (type_table.kindOf(type_table.stripQualifiers(st->fields[index])) ==
                TypeKind::GenericParam)
                continue;
            const TypeId value_type = inferExpr(default_id);
            if (!coerceValue(default_id, st->fields[index], value_type)) {
                reportCoercionFailure(decl.parameters[index].span, st->fields[index], value_type,
                                      "struct field default type mismatch for '" +
                                          decl.parameters[index].name + "'");
            }
        }
    }
}
void PerModuleSema::checkFunctionDefaults() {
    for (const auto &decl : snapshot.declarations()) {
        if (decl.kind != frontend::DeclKind::Function)
            continue;
        const TypeId fn_type = typeOfDecl(decl.id);
        const auto *fn       = type_table.function(fn_type);
        if (fn == nullptr)
            continue;
        bool saw_default = false;
        for (size_t index = 0; index < decl.parameters.size(); ++index) {
            const auto &param = decl.parameters[index];
            if (!param.defaultValue) {
                if (saw_default) {
                    report(param.span,
                           "parameter without a default cannot follow a parameter with a default",
                           diagnostics::err::TypeMismatch);
                }
                continue;
            }
            saw_default = true;
            if (index >= fn->params.size())
                continue;
            const TypeId value_type = typeOfExpr(param.defaultValue);
            if (value_type && !coerceValue(param.defaultValue, fn->params[index], value_type)) {
                reportCoercionFailure(param.span, fn->params[index], value_type,
                                      "parameter default type mismatch for '" + param.name + "'");
            }
        }
    }
}
bool PerModuleSema::missingArgsHaveDefaults(const frontend::Declaration &decl, size_t explicit_args,
                                            size_t receiver_offset,
                                            size_t slice_index) const noexcept {
    for (size_t index = receiver_offset + explicit_args; index < decl.parameters.size(); ++index) {
        if (slice_index != ~static_cast<size_t>(0) && index >= slice_index)
            break;
        if (!decl.parameters[index].defaultValue)
            return false;
    }
    return true;
}
TypeId PerModuleSema::functionDefaultType(const frontend::Declaration &decl, size_t param_index,
                                          const PerModuleSema &decl_sema) noexcept {
    if (param_index >= decl.parameters.size() || !decl.parameters[param_index].defaultValue)
        return kInvalidTypeId;
    if (decl.parameters[param_index].defaultValue.value > decl_sema.snapshot.expressions().size())
        return kInvalidTypeId;
    return decl_sema.typeOfExpr(decl.parameters[param_index].defaultValue);
}

} // namespace zith::sema::modern
