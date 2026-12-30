#include "comptime/generic-instantiate.hpp"
#include <functional>
#include <limits>
#include <string>

namespace zith::comptime {

namespace {

const frontend::Declaration *declarationFor(const session::CompilationSnapshot &snapshot,
                                            const session::ModuleKey &module,
                                            frontend::DeclId id) noexcept {
    if (!id)
        return nullptr;
    if (const auto *artifact = snapshot.findModule(module);
        artifact != nullptr && artifact->frontend != nullptr &&
        id.value <= artifact->frontend->declarations().size()) {
        return &artifact->frontend->declarations()[id.value - 1U];
    }
    // A call can name a declaration from another module; fall back to a linear
    // scan only in the uncommon import case so the mangled name stays stable.
    for (const auto &artifact_ptr : snapshot.modules()) {
        const auto *artifact = artifact_ptr.get();
        if (artifact == nullptr || artifact->frontend == nullptr)
            continue;
        if (artifact->key != module || id.value > artifact->frontend->declarations().size())
            continue;
        return &artifact->frontend->declarations()[id.value - 1U];
    }
    return nullptr;
}

const frontend::Declaration *declarationById(const session::CompilationSnapshot &snapshot,
                                             uint32_t decl_id) noexcept {
    for (const auto &artifact_ptr : snapshot.modules()) {
        const auto *artifact = artifact_ptr.get();
        if (artifact == nullptr || artifact->frontend == nullptr)
            continue;
        const auto &decls = artifact->frontend->declarations();
        if (decl_id >= 1U && decl_id <= decls.size() && decls[decl_id - 1U].id.value == decl_id)
            return &decls[decl_id - 1U];
    }
    return nullptr;
}

std::string_view baseTypeName(std::string_view name) noexcept {
    if (const size_t angle = name.find('<'); angle != std::string_view::npos)
        name = name.substr(0, angle);
    return name;
}

std::string concreteStructName(std::string_view base,
                               const memory::DynArray<sema::modern::TypeId> &fields,
                               const sema::modern::TypeTable &type_table) {
    std::string result(base);
    result += "<";
    bool first = true;
    for (const auto substituted : fields) {
        if (!first)
            result += ",";
        first = false;
        result += type_table.typeToString(substituted);
    }
    if (fields.empty()) {
        result += "?";
    }
    result += ">";
    return result;
}

std::string concreteTypeName(std::string_view base, const std::vector<sema::modern::TypeId> &args,
                             const sema::modern::TypeTable &type_table) {
    std::string result(base);
    result += "<";
    for (size_t i = 0; i < args.size(); ++i) {
        if (i != 0)
            result += ",";
        result += type_table.typeToString(args[i]);
    }
    result += ">";
    return result;
}

/// Collects generic call-binding keys reachable from `root`. Ordinary calls
/// are keyed by their callee expression; for-in plans are keyed by the loop.
void collectCallCallees(const frontend::FrontendSnapshot &frontend, const frontend::ExprId root,
                        std::vector<frontend::ExprId> &out, std::vector<uint8_t> &visited) {
    if (!root || root.value > frontend.expressions().size())
        return;
    if (visited[root.value] != 0U)
        return;
    visited[root.value] = 1U;
    const auto &expr    = frontend.expressions()[root.value - 1U];
    if (expr.kind == frontend::ExprKind::Call && !expr.operands.empty())
        out.push_back(expr.operands[0]);
    else if (expr.kind == frontend::ExprKind::ForIn)
        out.push_back(root);
    for (const auto operand : expr.operands)
        collectCallCallees(frontend, operand, out, visited);
    for (const auto condition : expr.conditions)
        collectCallCallees(frontend, condition, out, visited);
    if (expr.expansion)
        collectCallCallees(frontend, expr.expansion, out, visited);
    for (const auto stmt_id : expr.statements) {
        if (!stmt_id || stmt_id.value > frontend.statements().size())
            continue;
        const auto &stmt = frontend.statements()[stmt_id.value - 1U];
        collectCallCallees(frontend, stmt.expression, out, visited);
        collectCallCallees(frontend, stmt.binding.initializer, out, visited);
        for (const auto arg : stmt.arguments)
            collectCallCallees(frontend, arg, out, visited);
    }
}

} // namespace

GenericInstantiationPass::GenericInstantiationPass(const session::CompilationSnapshot &snapshot,
                                                   sema::modern::TypeTable &type_table)
    : snapshot_(snapshot), type_table_(type_table) {
    // Reserve the full cap up front so `InstantiationInstance *` returned by
    // `at()` stays valid even as nested calls append new instances while HIR
    // lowering walks a body. kMaxInstances is small enough that this is cheap.
    instances_.reserve(kMaxInstances);
}

const GenericCallBinding *
GenericInstantiationPass::callBinding(const session::ModuleKey &module,
                                      frontend::ExprId call) const noexcept {
    return calls_.get(callKey(module, call));
}

const InstantiationInstance *GenericInstantiationPass::at(size_t index) const noexcept {
    return index < instances_.size() ? &instances_[index] : nullptr;
}

uint64_t GenericInstantiationPass::callKey(const session::ModuleKey &module,
                                           frontend::ExprId call) noexcept {
    const uint32_t module_hash = static_cast<uint32_t>(std::hash<std::string>{}(module));
    return (static_cast<uint64_t>(call.value) << 32U) | module_hash;
}

GenericResolveStatus
GenericInstantiationPass::resolveMethodArgs(
    const size_t method_degree, const uint32_t method_decl_id,
    const std::vector<sema::modern::TypeId> &declared_types,
    const std::vector<sema::modern::TypeId> &argument_types,
    const sema::modern::TypeId declared_result, const sema::modern::TypeId expected_result,
    const std::vector<sema::modern::TypeId> &explicit_args,
    std::vector<sema::modern::TypeId> &out_args) const {
    return resolveTypes(method_degree, method_decl_id, explicit_args, declared_types,
                        argument_types, true, declared_result, expected_result, {}, out_args);
}

GenericResolveStatus
GenericInstantiationPass::resolveArgs(const sema::modern::FunctionType &fn, const size_t degree,
                                      const uint32_t decl_id,
                                      const std::vector<sema::modern::TypeId> &explicit_args,
                                      const std::vector<sema::modern::TypeId> &argument_types,
                                      const sema::modern::TypeId expected_result,
                                      const std::vector<bool> &weak_args,
                                      std::vector<sema::modern::TypeId> &out_args) const {
    std::vector<sema::modern::TypeId> declared_types;
    declared_types.reserve(fn.params.size());
    for (const auto param : fn.params)
        declared_types.push_back(param);
    return resolveTypes(degree, decl_id, explicit_args, declared_types, argument_types, true,
                        fn.result, expected_result, weak_args, out_args);
}

GenericResolveStatus GenericInstantiationPass::resolveStruct(
    const size_t degree, const uint32_t template_decl_id,
    const std::vector<sema::modern::TypeId> &explicit_args,
    const std::vector<sema::modern::TypeId> &declared_field_types,
    const std::vector<sema::modern::TypeId> &argument_types,
    std::vector<sema::modern::TypeId> &out_args) const {
    return resolveTypes(degree, template_decl_id, explicit_args, declared_field_types,
                        argument_types, false, sema::modern::TypeId{}, sema::modern::TypeId{},
                        {}, out_args);
}

GenericResolveStatus
GenericInstantiationPass::resolveTypes(const size_t degree, const uint32_t decl_id,
                                       const std::vector<sema::modern::TypeId> &explicit_args,
                                       const std::vector<sema::modern::TypeId> &declared_types,
                                       const std::vector<sema::modern::TypeId> &argument_types,
                                       const bool strict,
                                       const sema::modern::TypeId declared_result,
                                       const sema::modern::TypeId expected_result,
                                       const std::vector<bool> &weak_args,
                                       std::vector<sema::modern::TypeId> &out_args) const {
    if (degree == 0)
        return GenericResolveStatus::Arity;
    if (!explicit_args.empty() && explicit_args.size() != degree)
        return GenericResolveStatus::Arity;
    if (strict && explicit_args.size() == degree) {
        for (const auto arg : explicit_args)
            if (!arg)
                return GenericResolveStatus::CannotInfer;
        out_args = explicit_args;
        return GenericResolveStatus::Ok;
    }

    std::vector<sema::modern::TypeId> resolved(degree, sema::modern::TypeId{});
    for (size_t i = 0; i < degree; ++i)
        if (i < explicit_args.size())
            resolved[i] = explicit_args[i];

    // Inference is not limited to direct `T` parameters: `first<T>(p: Pair<T>)`
    // and generic method receivers put the parameter inside a named struct or
    // pointer type. The recursive walk below matches the declared shape against
    // the concrete argument and binds any usable generic origin.
    const auto inferredIndex = [&](uint32_t origin_decl, uint32_t origin_index) -> size_t {
        if (origin_decl == decl_id && origin_index < degree)
            return origin_index;
        const auto *call_decl = declarationById(snapshot_, decl_id);
        const auto *origin    = declarationById(snapshot_, origin_decl);
        if (call_decl == nullptr || origin == nullptr ||
            origin_index >= origin->genericParams.size())
            return ~size_t{0};
        const std::string_view origin_name = origin->genericParams[origin_index].name;
        for (size_t index = 0; index < call_decl->genericParams.size(); ++index) {
            if (call_decl->genericParams[index].name == origin_name)
                return index;
        }
        return ~size_t{0};
    };

    bool failed      = false;
    // Only parameters that mention a generic parameter carry inference
    // information. A concrete parameter such as `n: i64` or `a: dyn Allocator`
    // must not fail inference just because the argument widens or coerces to
    // it (an `i32` literal for an `i64`, a struct for a `dyn` interface); that
    // coercion is validated separately at the call site.
    const auto mentionsGeneric = [&](auto &&self, sema::modern::TypeId type,
                                     unsigned depth = 0U) -> bool {
        if (!type || depth >= 16U)
            return false;
        type = type_table_.stripQualifiers(type);
        if (type_table_.kindOf(type) == sema::modern::TypeKind::GenericParam)
            return true;
        if (const auto *alias = type_table_.alias(type))
            return self(self, alias->target, depth + 1U);
        if (const auto *nominal = type_table_.nominal(type))
            return self(self, nominal->target, depth + 1U);
        if (const auto *opt = type_table_.optional(type))
            return self(self, opt->inner, depth + 1U);
        if (const auto *ptr = type_table_.pointer(type))
            return self(self, ptr->pointee, depth + 1U);
        if (const auto *slice = type_table_.slice(type))
            return self(self, slice->element, depth + 1U);
        if (const auto *array = type_table_.array(type))
            return self(self, array->element, depth + 1U);
        if (const auto *nested = type_table_.function(type)) {
            for (const auto param : nested->params)
                if (self(self, param, depth + 1U))
                    return true;
            return self(self, nested->result, depth + 1U);
        }
        if (const auto *failable = type_table_.failable(type))
            return self(self, failable->inner, depth + 1U);
        if (const auto *dyn = type_table_.dyn_type(type))
            return self(self, dyn->target, depth + 1U);
        if (const auto *st = type_table_.struct_type(type)) {
            for (const auto arg : st->args)
                if (self(self, arg, depth + 1U))
                    return true;
            for (const auto field : st->fields)
                if (self(self, field, depth + 1U))
                    return true;
            return false;
        }
        if (const auto *ut = type_table_.union_type(type)) {
            for (const auto member : ut->members)
                if (self(self, member, depth + 1U))
                    return true;
            return false;
        }
        if (const auto *sum = type_table_.sum(type)) {
            for (const auto member : sum->members)
                if (self(self, member, depth + 1U))
                    return true;
            return false;
        }
        return false;
    };
    // Parameters bound from a weak argument (an unsuffixed numeric literal that
    // the call-site coercion would adapt anyway) may be overridden by a later
    // strong binding, such as the expected result type of a contextual call.
    std::vector<bool> weak_resolved(degree, false);
    const auto unify = [&](auto &&self, sema::modern::TypeId param, sema::modern::TypeId arg,
                           const bool weak) -> void {
        if ((strict && failed) || !param || !arg)
            return;
        // A parameter with no generic occurrence cannot bind anything; leave
        // its type checking to the ordinary call-site coercion.
        if (!mentionsGeneric(mentionsGeneric, param))
            return;
        // A borrow parameter is represented as `*lend T` in the sema ABI. For
        // generic inference the call-site annotation carries the pointee type,
        // so a raw value can be unified against the declared pointer's pointee.
        if (const auto *ptr = type_table_.pointer(type_table_.stripQualifiers(param));
            ptr != nullptr) {
            const auto *pointee_qual = type_table_.qualified(type_table_.canonical(ptr->pointee));
            if (pointee_qual != nullptr &&
                (pointee_qual->ownership == types::OwnershipKind::Lend ||
                 pointee_qual->ownership == types::OwnershipKind::View)) {
                if (type_table_.kindOf(type_table_.stripQualifiers(arg)) ==
                    sema::modern::TypeKind::Pointer) {
                    if (const auto *arg_ptr = type_table_.pointer(type_table_.stripQualifiers(arg));
                        arg_ptr != nullptr)
                        arg = type_table_.stripQualifiers(arg_ptr->pointee);
                } else {
                    // `view self` and `lend self` are lowered to a borrow
                    // pointer in the declared ABI, but expression inference
                    // keeps the pointee type for the argument (`Entry<K>`
                    // rather than `*view Entry<K>`). Unify directly with that
                    // pointee so a generic callee can bind its own `K` to the
                    // caller's `K`.
                }
                param = ptr->pointee;
            }
        }
        param = type_table_.stripQualifiers(param);
        arg   = type_table_.stripQualifiers(arg);

        uint32_t origin_decl = 0;
        uint32_t origin_idx  = 0;
        type_table_.genericParamOrigin(param, &origin_decl, &origin_idx);
        if (origin_decl != 0 && origin_idx < degree) {
            const size_t target = inferredIndex(origin_decl, origin_idx);
            if (target == ~size_t{0} || target >= degree) {
                failed = true;
                return;
            }
            if (resolved[target]) {
                const bool same =
                    resolved[target] == arg ||
                    type_table_.stripQualifiers(resolved[target]) ==
                        type_table_.stripQualifiers(arg);
                if (same)
                    return;
                if (!weak && weak_resolved[target]) {
                    // A strong binding replaces an earlier weak literal binding.
                    resolved[target]      = arg;
                    weak_resolved[target] = false;
                    return;
                }
                if (strict && !weak)
                    failed = true;
                return;
            }
            resolved[target]      = arg;
            weak_resolved[target] = weak;
            return;
        }

        if (param == arg)
            return;

        if (const auto *alias = type_table_.alias(param)) {
            self(self, alias->target, arg, weak);
            return;
        }
        if (const auto *nominal = type_table_.nominal(param)) {
            if (const auto *arg_nominal = type_table_.nominal(arg)) {
                self(self, nominal->target, arg_nominal->target, weak);
                return;
            }
            self(self, nominal->target, arg, weak);
            return;
        }

        const sema::modern::TypeKind p_kind = type_table_.kindOf(param);
        const sema::modern::TypeKind a_kind = type_table_.kindOf(arg);
        if (p_kind != a_kind) {
            if (strict && p_kind == sema::modern::TypeKind::Optional) {
                const auto *coercive_opt = type_table_.optional(param);
                if (coercive_opt != nullptr) {
                    // `i32` is a normal argument for `?T`, `?T` is a normal
                    // argument for `??T`, and `?i32` is a normal argument for
                    // `??T`. Wrap the argument in the declared optional layers
                    // before binding `T`, so generic inference matches the
                    // coercion the call site will lower. Only optional
                    // coercion is eligible; other coercions stay exact.
                    std::vector<sema::modern::TypeId> probe(degree, sema::modern::TypeId{});
                    for (size_t i = 0; i < degree; ++i)
                        probe[i] = resolved[i];
                    bool probe_failed      = false;
                    const auto probe_unify = [&](auto &&probe_self,
                                                 sema::modern::TypeId probe_param,
                                                 sema::modern::TypeId probe_arg) -> void {
                        if (probe_failed || !probe_param || !probe_arg)
                            return;
                        probe_param = type_table_.stripQualifiers(probe_param);
                        probe_arg   = type_table_.stripQualifiers(probe_arg);

                        uint32_t probe_origin_decl = 0;
                        uint32_t probe_origin_idx  = 0;
                        type_table_.genericParamOrigin(probe_param, &probe_origin_decl,
                                                       &probe_origin_idx);
                        if (probe_origin_decl != 0 && probe_origin_idx < degree) {
                            const size_t target =
                                inferredIndex(probe_origin_decl, probe_origin_idx);
                            if (target == ~size_t{0} || target >= degree) {
                                probe_failed = true;
                                return;
                            }
                            if (probe[target] && probe[target] != probe_arg &&
                                type_table_.stripQualifiers(probe[target]) !=
                                    type_table_.stripQualifiers(probe_arg)) {
                                probe_failed = true;
                                return;
                            }
                            probe[target] = probe_arg;
                            return;
                        }
                        if (probe_param == probe_arg)
                            return;
                        if (const auto *probe_alias = type_table_.alias(probe_param)) {
                            probe_self(probe_self, probe_alias->target, probe_arg);
                            return;
                        }
                        const sema::modern::TypeKind probe_p_kind = type_table_.kindOf(probe_param);
                        const sema::modern::TypeKind probe_a_kind = type_table_.kindOf(probe_arg);
                        if (probe_p_kind != probe_a_kind) {
                            probe_failed = true;
                            return;
                        }
                        switch (probe_p_kind) {
                        case sema::modern::TypeKind::Pointer:
                            if (const auto *pp = type_table_.pointer(probe_param);
                                pp != nullptr && type_table_.pointer(probe_arg) != nullptr)
                                probe_self(probe_self, pp->pointee,
                                           type_table_.pointer(probe_arg)->pointee);
                            else
                                probe_failed = true;
                            break;
                        case sema::modern::TypeKind::Optional:
                            if (const auto *ppo = type_table_.optional(probe_param);
                                ppo != nullptr && type_table_.optional(probe_arg) != nullptr)
                                probe_self(probe_self, ppo->inner,
                                           type_table_.optional(probe_arg)->inner);
                            else
                                probe_failed = true;
                            break;
                        case sema::modern::TypeKind::Array:
                            if (const auto *pa = type_table_.array(probe_param);
                                pa != nullptr && type_table_.array(probe_arg) != nullptr &&
                                pa->size == type_table_.array(probe_arg)->size)
                                probe_self(probe_self, pa->element,
                                           type_table_.array(probe_arg)->element);
                            else
                                probe_failed = true;
                            break;
                        case sema::modern::TypeKind::Slice:
                            if (const auto *ps = type_table_.slice(probe_param);
                                ps != nullptr && type_table_.slice(probe_arg) != nullptr)
                                probe_self(probe_self, ps->element,
                                           type_table_.slice(probe_arg)->element);
                            else
                                probe_failed = true;
                            break;
                        case sema::modern::TypeKind::Failable:
                            if (const auto *pf = type_table_.failable(probe_param);
                                pf != nullptr && type_table_.failable(probe_arg) != nullptr)
                                probe_self(probe_self, pf->inner,
                                           type_table_.failable(probe_arg)->inner);
                            else
                                probe_failed = true;
                            break;
                        case sema::modern::TypeKind::Struct: {
                            const auto *ps  = type_table_.struct_type(probe_param);
                            const auto *as_ = type_table_.struct_type(probe_arg);
                            if (ps != nullptr && as_ != nullptr &&
                                baseTypeName(ps->name) == baseTypeName(as_->name) &&
                                ps->fields.size() == as_->fields.size()) {
                                // Generic structs carry their concrete arguments
                                // as metadata. Prefer those over field scans so
                                // `Entry<K>` from different callers keeps its own
                                // K binding while still mapping by index.
                                if (ps->args.size() == as_->args.size() && !ps->args.empty()) {
                                    for (size_t i = 0; i < ps->args.size(); ++i)
                                        probe_self(probe_self, ps->args[i], as_->args[i]);
                                } else {
                                    for (size_t i = 0; i < ps->fields.size(); ++i)
                                        probe_self(probe_self, ps->fields[i], as_->fields[i]);
                                }
                            } else {
                                probe_failed = true;
                            }
                            break;
                        }
                        case sema::modern::TypeKind::Union: {
                            const auto *pu = type_table_.union_type(probe_param);
                            const auto *au = type_table_.union_type(probe_arg);
                            if (pu != nullptr && au != nullptr &&
                                baseTypeName(pu->name) == baseTypeName(au->name) &&
                                pu->members.size() == au->members.size()) {
                                for (size_t i = 0; i < pu->members.size(); ++i)
                                    probe_self(probe_self, pu->members[i], au->members[i]);
                            } else {
                                probe_failed = true;
                            }
                            break;
                        }
                        default:
                            probe_failed = true;
                            break;
                        }
                    };

                    sema::modern::TypeId peeled_param = coercive_opt->inner;
                    while (type_table_.kindOf(type_table_.stripQualifiers(peeled_param)) ==
                           sema::modern::TypeKind::Optional) {
                        const auto *peel =
                            type_table_.optional(type_table_.stripQualifiers(peeled_param));
                        if (peel == nullptr)
                            break;
                        peeled_param = peel->inner;
                    }
                    probe_unify(probe_unify, peeled_param, arg);
                    if (!probe_failed) {
                        for (size_t i = 0; i < degree; ++i)
                            resolved[i] = probe[i];
                        return;
                    }
                }
                failed = true;
                return;
            }
            if (strict)
                failed = true;
            return;
        }
        switch (p_kind) {
        case sema::modern::TypeKind::Pointer:
            if (const auto *pp = type_table_.pointer(param);
                pp != nullptr && type_table_.pointer(arg) != nullptr)
                self(self, pp->pointee, type_table_.pointer(arg)->pointee, weak);
            else if (strict)
                failed = true;
            break;
        case sema::modern::TypeKind::Optional:
            if (const auto *po = type_table_.optional(param);
                po != nullptr && type_table_.optional(arg) != nullptr)
                self(self, po->inner, type_table_.optional(arg)->inner, weak);
            else if (strict)
                failed = true;
            break;
        case sema::modern::TypeKind::Array:
            if (const auto *pa = type_table_.array(param);
                pa != nullptr && type_table_.array(arg) != nullptr) {
                const auto *aa = type_table_.array(arg);
                if (pa->size != aa->size && strict)
                    failed = true;
                else if (pa->size == aa->size)
                    self(self, pa->element, aa->element, weak);
            } else {
                if (strict)
                    failed = true;
            }
            break;
        case sema::modern::TypeKind::Slice:
            if (const auto *ps = type_table_.slice(param);
                ps != nullptr && type_table_.slice(arg) != nullptr)
                self(self, ps->element, type_table_.slice(arg)->element, weak);
            else if (strict)
                failed = true;
            break;
        case sema::modern::TypeKind::Failable:
            if (const auto *pf = type_table_.failable(param);
                pf != nullptr && type_table_.failable(arg) != nullptr)
                self(self, pf->inner, type_table_.failable(arg)->inner, weak);
            else if (strict)
                failed = true;
            break;
        case sema::modern::TypeKind::Function: {
            const auto *pf = type_table_.function(param);
            const auto *af = type_table_.function(arg);
            if (pf != nullptr && af != nullptr && pf->params.size() == af->params.size()) {
                for (size_t i = 0; i < pf->params.size(); ++i)
                    self(self, pf->params[i], af->params[i], weak);
                self(self, pf->result, af->result, weak);
            } else {
                if (strict)
                    failed = true;
            }
            break;
        }
        case sema::modern::TypeKind::Sum: {
            const auto *ps  = type_table_.sum(param);
            const auto *as_ = type_table_.sum(arg);
            if (ps != nullptr && as_ != nullptr && ps->members.size() == as_->members.size()) {
                for (size_t i = 0; i < ps->members.size(); ++i)
                    self(self, ps->members[i], as_->members[i], weak);
            } else {
                if (strict)
                    failed = true;
            }
            break;
        }
        case sema::modern::TypeKind::Struct: {
            const auto *ps  = type_table_.struct_type(param);
            const auto *as_ = type_table_.struct_type(arg);
            if (ps != nullptr && as_ != nullptr &&
                baseTypeName(ps->name) == baseTypeName(as_->name) &&
                ps->fields.size() == as_->fields.size()) {
                if (ps->args.size() == as_->args.size() && !ps->args.empty()) {
                    for (size_t i = 0; i < ps->args.size(); ++i)
                        self(self, ps->args[i], as_->args[i], weak);
                } else {
                    for (size_t i = 0; i < ps->fields.size(); ++i)
                        self(self, ps->fields[i], as_->fields[i], weak);
                }
            } else {
                if (strict)
                    failed = true;
            }
            break;
        }
        case sema::modern::TypeKind::Union: {
            const auto *pu = type_table_.union_type(param);
            const auto *au = type_table_.union_type(arg);
            if (pu != nullptr && au != nullptr &&
                baseTypeName(pu->name) == baseTypeName(au->name) &&
                pu->members.size() == au->members.size()) {
                for (size_t i = 0; i < pu->members.size(); ++i)
                    self(self, pu->members[i], au->members[i], weak);
            } else {
                if (strict)
                    failed = true;
            }
            break;
        }
        case sema::modern::TypeKind::Qualified:
        case sema::modern::TypeKind::Alias:
        case sema::modern::TypeKind::Nominal:
            // Handled above after stripping; reaching here is an interned shape
            // the concrete pass does not currently match structurally.
            if (strict)
                failed = true;
            break;
        default:
            if (strict)
                failed = true;
            break;
        }
    };

    for (size_t p = 0; p < declared_types.size() && p < argument_types.size(); ++p)
        unify(unify, declared_types[p], argument_types[p],
              p < weak_args.size() && weak_args[p]);
    if (strict && failed)
        return GenericResolveStatus::CannotInfer;

    // Contextual inference: when the call's result type is used in a position
    // with a known expected type (a binding annotation or a declared return
    // type), unify the declared result shape against that expectation so
    // result-only parameters such as `fn Ok<T,E>(): Result<T,E>` or
    // `fn new<T>(): ?*T` bind from the context instead of requiring explicit
    // type arguments. Call arguments bind against parameter types above; they
    // do not supply this expected result type. Existing argument bindings keep
    // priority: this unify only fills parameters still unbound or checks
    // agreement.
    if (declared_result && expected_result)
        unify(unify, declared_result, expected_result, false);
    if (strict && failed)
        return GenericResolveStatus::CannotInfer;

    for (const auto arg : resolved) {
        if (!arg)
            return GenericResolveStatus::CannotInfer;
    }
    out_args = std::move(resolved);
    return GenericResolveStatus::Ok;
}

size_t GenericInstantiationPass::bindCall(const session::ModuleKey &module, frontend::ExprId callee,
                                          const session::ModuleKey &target_module,
                                          frontend::DeclId decl, InstanceArgs args) {
    const size_t index = ensureInstance(target_module, decl, std::move(args));
    if (index == ~size_t{0})
        return index;
    calls_.insert(callKey(module, callee),
                  GenericCallBinding{module, callee, index});
    return index;
}

size_t GenericInstantiationPass::ensureInstance(const session::ModuleKey &target_module,
                                                frontend::DeclId decl, InstanceArgs args) {
    for (size_t i = 0; i < instances_.size(); ++i) {
        const auto &existing = instances_[i];
        if (existing.module == target_module && existing.decl == decl &&
            existing.owner_decl == args.owner_decl && existing.owner_args == args.owner_args &&
            existing.method_args == args.method_args) {
            return i;
        }
    }
    if (instances_.size() >= kMaxInstances)
        return ~size_t{0};
    InstantiationInstance instance;
    instance.module     = target_module;
    instance.decl       = decl;
    instance.owner_decl = args.owner_decl;
    instance.owner_args = std::move(args.owner_args);
    instance.method_args = std::move(args.method_args);
    // The combined list is the instance identity: owner arguments first, then
    // the function's own arguments (ADR-0066 D1).
    instance.args.reserve(instance.owner_args.size() + instance.method_args.size());
    instance.args.insert(instance.args.end(), instance.owner_args.begin(),
                         instance.owner_args.end());
    instance.args.insert(instance.args.end(), instance.method_args.begin(),
                         instance.method_args.end());
    instances_.push_back(std::move(instance));
    return instances_.size() - 1U;
}

sema::modern::TypeId
GenericInstantiationPass::substituteType(const sema::modern::TypeId type,
                                         const std::vector<sema::modern::TypeId> &args) const {
    // A single combined list is treated as the method list: this preserves the
    // legacy behavior for callers that have no owner/method split (free generic
    // functions, type-expression substitution, nested-argument substitution).
    const GenericSubstitution subst{0U, nullptr, &args};
    return substituteTypeSplit(type, subst);
}

sema::modern::TypeId
GenericInstantiationPass::substituteTypeSplit(const sema::modern::TypeId type,
                                              const GenericSubstitution &subst) const {
    if (!type)
        return type;

    const auto recurse = [&](sema::modern::TypeId inner) {
        return substituteTypeSplit(inner, subst);
    };
    // The combined order is owner args followed by method args, matching the
    // instance's `args` list. Used for concrete-name spelling (diagnostics and
    // cache only, never the symbol).
    const std::vector<sema::modern::TypeId> combined = [&]() {
        std::vector<sema::modern::TypeId> merged;
        if (subst.owner_args != nullptr) {
            merged.reserve(subst.owner_args->size() +
                           (subst.method_args != nullptr ? subst.method_args->size() : 0U));
            merged.insert(merged.end(), subst.owner_args->begin(), subst.owner_args->end());
        }
        if (subst.method_args != nullptr)
            merged.insert(merged.end(), subst.method_args->begin(), subst.method_args->end());
        return merged;
    }();

    // Preserve memory qualifiers while substituting their inner type. The
    // switch below intentionally reaches the bare entry after peeling aliases
    // and nominals that may hide a generic parameter.
    if (const auto *qualified = type_table_.qualified(type))
        return type_table_.internQualified(recurse(qualified->inner), qualified->ownership,
                                           qualified->isMut);
    if (const auto *alias = type_table_.alias(type)) {
        if (const auto named = type_table_.namedTypeName(type); !named.empty()) {
            const sema::modern::TypeId substituted = recurse(alias->target);
            const std::string concrete             = concreteTypeName(named, combined, type_table_);
            const sema::modern::TypeId existing    = type_table_.lookupNamed(concrete);
            if (existing)
                return sema::modern::TypeId{existing};
            const sema::modern::TypeId reified = type_table_.internAlias(concrete, substituted);
            type_table_.setDefiningModule(reified, type_table_.definingModule(type));
            type_table_.registerNamed(concrete, reified);
            return reified;
        }
        return type_table_.internAlias(recurse(alias->target));
    }
    if (const auto *nominal = type_table_.nominal(type)) {
        if (const auto named = type_table_.namedTypeName(type); !named.empty()) {
            const sema::modern::TypeId substituted = recurse(nominal->target);
            const std::string concrete             = concreteTypeName(named, combined, type_table_);
            const sema::modern::TypeId existing    = type_table_.lookupNamed(concrete);
            if (existing)
                return sema::modern::TypeId{existing};
            const sema::modern::TypeId reified = type_table_.internNominal(concrete, substituted);
            type_table_.setDefiningModule(reified, type_table_.definingModule(type));
            type_table_.registerNamed(concrete, reified);
            return reified;
        }
        return type_table_.internNominal(nominal->name, recurse(nominal->target));
    }

    const sema::modern::TypeId resolved = type_table_.stripQualifiers(type);
    uint32_t origin_decl                = 0;
    uint32_t origin_index               = 0;
    type_table_.genericParamOrigin(resolved, &origin_decl, &origin_index);
    if (origin_decl != 0) {
        const std::vector<sema::modern::TypeId> *list =
            (subst.owner_args != nullptr && origin_decl == subst.owner_decl) ? subst.owner_args
                                                                             : subst.method_args;
        if (list != nullptr && origin_index < list->size())
            return (*list)[origin_index];
    }

    switch (type_table_.kindOf(resolved)) {
    case sema::modern::TypeKind::Pointer:
        if (const auto *ptr = type_table_.pointer(resolved))
            return type_table_.internPointer(recurse(ptr->pointee));
        break;
    case sema::modern::TypeKind::Optional:
        if (const auto *opt = type_table_.optional(resolved))
            return type_table_.internOptional(recurse(opt->inner));
        break;
    case sema::modern::TypeKind::Array:
        if (const auto *array = type_table_.array(resolved))
            return type_table_.internArray(recurse(array->element), array->size);
        break;
    case sema::modern::TypeKind::Slice:
        if (const auto *slice = type_table_.slice(resolved))
            return type_table_.internSlice(recurse(slice->element));
        break;
    case sema::modern::TypeKind::Function: {
        const auto *fn = type_table_.function(resolved);
        if (fn != nullptr) {
            auto &params = type_table_.makeTypeStorage();
            for (const auto param : fn->params)
                params.push(recurse(param));
            return type_table_.internFunction(params, recurse(fn->result));
        }
        break;
    }
    case sema::modern::TypeKind::Sum: {
        if (const auto *sum = type_table_.sum(resolved)) {
            auto &members = type_table_.makeTypeStorage();
            for (const auto member : sum->members)
                members.push(recurse(member));
            return type_table_.internSum(members);
        }
        break;
    }
    case sema::modern::TypeKind::Struct: {
        if (const auto *st = type_table_.struct_type(resolved)) {
            // A struct that mentions no generic parameter needs no substitution:
            // reifying it here would append the enclosing instance's arguments
            // and mint a bogus `Inner<i32>` from a plain `Inner`. That wrong id
            // then fails `sameType` against the unparameterized field type
            // (ADR-0066 D6). Only types whose fields/args actually mention a
            // generic parameter are reified.
            if (!typeMentionsGeneric(resolved))
                return type;
            auto &fields = type_table_.makeTypeStorage();
            auto &meta   = type_table_.makeFieldMetaStorage();
            for (const auto field : st->fields)
                fields.push(recurse(field));
            if (st->field_meta.size() >= fields.size()) {
                for (size_t field_index = 0; field_index < fields.size(); ++field_index)
                    meta.push(sema::modern::FieldMeta{st->field_meta[field_index].visibility,
                                                      st->field_meta[field_index].modDepth,
                                                      st->field_meta[field_index].owner});
            }
            const std::string_view base = baseTypeName(st->name);
            const std::string concrete  = concreteTypeName(base, combined, type_table_);
            if (const sema::modern::TypeId existing =
                    type_table_.lookupReifiedStruct(concrete, combined))
                return existing;
            const sema::modern::TypeId reified =
                type_table_.internStruct(concrete, fields, &st->field_names, &meta, &combined,
                                         st->explicit_alignment, st->isComponent);
            type_table_.setDefiningModule(reified, type_table_.definingModule(resolved));
            type_table_.registerNamed(concrete, reified);
            return reified;
        }
        break;
    }
    case sema::modern::TypeKind::Enum: {
        if (const auto *et = type_table_.enum_type(resolved)) {
            // A non-generic enum (`PushError`, `Color`) has no parameters to
            // substitute; reifying it would append the enclosing instance's
            // arguments and mint a bogus `PushError<i32>` that no longer matches
            // the plain `PushError` field type (ADR-0066 D6).
            if (!typeMentionsGeneric(resolved))
                return type;
            const std::string concrete =
                concreteTypeName(baseTypeName(et->name), combined, type_table_);
            if (const sema::modern::TypeId existing = type_table_.lookupNamed(concrete))
                return existing;
            auto &variant_names = type_table_.makeStringStorage();
            for (const auto name_view : et->variant_names)
                variant_names.push(name_view);
            auto &discs = type_table_.makeDiscStorage();
            for (const auto disc : et->discriminants)
                discs.push(disc);
            const sema::modern::TypeId reified = type_table_.internEnum(
                concrete, recurse(et->underlying), variant_names, discs);
            type_table_.setDefiningModule(reified, type_table_.definingModule(resolved));
            type_table_.registerNamed(concrete, reified);
            return reified;
        }
        break;
    }
    case sema::modern::TypeKind::Union: {
        if (const auto *ut = type_table_.union_type(resolved)) {
            // Same as the struct/enum arms: a union with no generic members must
            // not be reified against the enclosing instance's arguments.
            if (!typeMentionsGeneric(resolved))
                return type;
            auto &members = type_table_.makeTypeStorage();
            for (const auto member : ut->members)
                members.push(recurse(member));
            // The concrete name must come from the substituted members, not the
            // template's `T`/`E` spellings, or every instance would collapse to
            // `Result<T,E>` and share one (wrong) concrete union.
            const std::string concrete =
                concreteStructName(baseTypeName(ut->name), members, type_table_);
            if (const sema::modern::TypeId existing = type_table_.lookupNamed(concrete))
                return existing;
            const sema::modern::TypeId reified =
                type_table_.internUnion(concrete, members, ut->is_tagged);
            type_table_.setDefiningModule(reified, type_table_.definingModule(resolved));
            type_table_.registerNamed(concrete, reified);
            return reified;
        }
        break;
    }
    case sema::modern::TypeKind::Failable:
        if (const auto *failable = type_table_.failable(resolved))
            return type_table_.internFailable(recurse(failable->inner));
        break;
    default:
        break;
    }
    return type;
}

sema::modern::TypeId
GenericInstantiationPass::substituteFunction(const sema::modern::FunctionType &fn,
                                             const std::vector<sema::modern::TypeId> &args) const {
    return substituteFunctionSplit(fn, GenericSubstitution{0U, nullptr, &args});
}

sema::modern::TypeId
GenericInstantiationPass::substituteFunctionSplit(const sema::modern::FunctionType &fn,
                                                  const GenericSubstitution &subst) const {
    auto &params = type_table_.makeTypeStorage();
    for (const auto param : fn.params)
        params.push(substituteTypeSplit(param, subst));
    return type_table_.internFunction(params, substituteTypeSplit(fn.result, subst));
}

bool GenericInstantiationPass::typeMentionsGeneric(const sema::modern::TypeId type) const {
    const auto visit = [&](auto &&self, sema::modern::TypeId current,
                           unsigned depth) -> bool {
        if (!current || depth >= 16U)
            return false;
        current = type_table_.stripQualifiers(current);
        if (type_table_.kindOf(current) == sema::modern::TypeKind::GenericParam)
            return true;
        if (const auto *alias = type_table_.alias(current))
            return self(self, alias->target, depth + 1U);
        if (const auto *nominal = type_table_.nominal(current))
            return self(self, nominal->target, depth + 1U);
        if (const auto *opt = type_table_.optional(current))
            return self(self, opt->inner, depth + 1U);
        if (const auto *ptr = type_table_.pointer(current))
            return self(self, ptr->pointee, depth + 1U);
        if (const auto *slice = type_table_.slice(current))
            return self(self, slice->element, depth + 1U);
        if (const auto *array = type_table_.array(current))
            return self(self, array->element, depth + 1U);
        if (const auto *nested = type_table_.function(current)) {
            for (const auto param : nested->params)
                if (self(self, param, depth + 1U))
                    return true;
            return self(self, nested->result, depth + 1U);
        }
        if (const auto *failable = type_table_.failable(current))
            return self(self, failable->inner, depth + 1U);
        if (const auto *dyn = type_table_.dyn_type(current))
            return self(self, dyn->target, depth + 1U);
        if (const auto *st = type_table_.struct_type(current)) {
            for (const auto arg : st->args)
                if (self(self, arg, depth + 1U))
                    return true;
            for (const auto field : st->fields)
                if (self(self, field, depth + 1U))
                    return true;
            return false;
        }
        if (const auto *ut = type_table_.union_type(current)) {
            for (const auto member : ut->members)
                if (self(self, member, depth + 1U))
                    return true;
            return false;
        }
        if (const auto *sum = type_table_.sum(current)) {
            for (const auto member : sum->members)
                if (self(self, member, depth + 1U))
                    return true;
            return false;
        }
        return false;
    };
    return visit(visit, type, 0U);
}

std::vector<sema::modern::TypeId>
GenericInstantiationPass::substituteArgs(const std::vector<sema::modern::TypeId> &args,
                                         const std::vector<sema::modern::TypeId> &enclosing) const {
    std::vector<sema::modern::TypeId> result;
    result.reserve(args.size());
    for (const auto arg : args)
        result.push_back(substituteType(arg, enclosing));
    return result;
}

GenericInstantiationPass::InstanceArgs
GenericInstantiationPass::substituteInstanceArgs(const InstanceArgs &args,
                                                 const GenericSubstitution &enclosing) const {
    InstanceArgs result;
    result.owner_decl = args.owner_decl;
    result.owner_args.reserve(args.owner_args.size());
    for (const auto arg : args.owner_args)
        result.owner_args.push_back(substituteTypeSplit(arg, enclosing));
    result.method_args.reserve(args.method_args.size());
    for (const auto arg : args.method_args)
        result.method_args.push_back(substituteTypeSplit(arg, enclosing));
    return result;
}

bool GenericInstantiationPass::instanceIsAbstract(
    const InstantiationInstance &instance) const {
    for (const auto arg : instance.args)
        if (typeMentionsGeneric(arg))
            return true;
    return false;
}

void GenericInstantiationPass::concretizeNestedInstances() {
    // A generic body's nested generic calls are recorded once, against the
    // template's own type parameters (for example `reserve<K, V>` inside
    // `HashMap<K, V>`). Those bindings never mention the concrete arguments,
    // so each concrete instance of the enclosing function needs its own
    // concrete instances of the callees. Walk every concrete instance's body,
    // substitute the enclosing arguments into each bound call, and materialize
    // the result. Repeat until no new instance appears so transitive chains
    // (`outer<T>` -> `mid<T>` -> `inner<T>`) are fully closed.
    std::vector<uint8_t> visited;
    std::vector<frontend::ExprId> callees;
    for (size_t cursor = 0; cursor < instances_.size(); ++cursor) {
        const InstantiationInstance source = instances_[cursor];
        if (instanceIsAbstract(source))
            continue;
        const auto *module = snapshot_.findModule(source.module);
        if (module == nullptr || module->frontend == nullptr)
            continue;
        const auto *decl = declarationFor(snapshot_, source.module, source.decl);
        if (decl == nullptr || !decl->body)
            continue;

        const auto &frontend = *module->frontend;
        visited.assign(frontend.expressions().size() + 1U, 0U);
        callees.clear();
        collectCallCallees(frontend, decl->body, callees, visited);
        for (const auto callee : callees) {
            const auto *binding = calls_.get(callKey(source.module, callee));
            if (binding == nullptr)
                continue;
            const auto *bound = at(binding->instance);
            if (bound == nullptr || !instanceIsAbstract(*bound))
                continue;
            const InstanceArgs bound_args{bound->owner_decl, bound->owner_args, bound->method_args};
            InstanceArgs concrete = substituteInstanceArgs(bound_args, source.substitution());
            bool still_abstract = false;
            const auto mentions = [&](const std::vector<sema::modern::TypeId> &list) {
                for (const auto arg : list)
                    if (typeMentionsGeneric(arg))
                        return true;
                return false;
            };
            still_abstract = mentions(concrete.owner_args) || mentions(concrete.method_args);
            if (still_abstract)
                continue;
            (void)ensureInstance(bound->module, bound->decl, std::move(concrete));
        }
    }
}

} // namespace zith::comptime
