#include "codegen-emit.hpp"

#include "common/overloaded.hpp"
#include "diagnostics/error-codes.hpp"
#include "types/type-kind.hpp"

#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>

namespace zith::codegen {

llvm::Value *CodeGenEmit::emitAddrOf(hir::HirExprId id, const hir::HirModule &mod) {
    auto &operandExpr = mod.getExpr(id);
    if (std::holds_alternative<hir::HirExternalGlobalAddr>(operandExpr))
        return emitExpr(id, mod);
    // A top-level const aggregate (e.g. a dispatch table) is already storage:
    // take its address so indexing reads through the global instead of
    // materializing a copy of the whole array on the stack at every use site.
    if (auto *global_load = std::get_if<hir::HirGlobalConstLoad>(&operandExpr)) {
        if (module_ == nullptr)
            return nullptr;
        const auto name = interner_.lookup(global_load->name);
        return module_->getNamedGlobal(llvm::StringRef(name.data(), name.size()));
    }
    if (auto *var = std::get_if<hir::HirVar>(&operandExpr))
        return emitVarAddr(*var);
    if (auto *slot_load = std::get_if<hir::HirSlotLoad>(&operandExpr)) {
        if (slot_load->slot >= slots_.size())
            return nullptr;
        return slots_[slot_load->slot];
    }
    if (auto *slot_addr = std::get_if<hir::HirSlotAddr>(&operandExpr)) {
        if (slot_addr->slot >= slots_.size())
            return nullptr;
        return slots_[slot_addr->slot];
    }
    if (auto *field = std::get_if<hir::HirField>(&operandExpr))
        return emitFieldAddr(*field, mod);
    if (auto *index = std::get_if<hir::HirIndex>(&operandExpr))
        return emitIndexAddr(*index, mod);
    if (auto *unary = std::get_if<hir::HirUnary>(&operandExpr)) {
        if (unary->op == hir::HirUnaryOp::Deref)
            return emitExpr(unary->operand, mod); // `*p` is addressed by the pointer itself
    }
    if (auto *union_cast = std::get_if<hir::HirUnionCast>(&operandExpr)) {
        if (types_.kindOf(union_cast->from) != types::TypeKind::Union &&
            types_.kindOf(union_cast->to) == types::TypeKind::Union) {
            auto *union_ll = typeGen_.lower(union_cast->to);
            auto *storage  = emitHoistedAlloca(union_ll);
            builder_.CreateStore(llvm::ConstantAggregateZero::get(union_ll), storage);
            auto *value = emitExpr(union_cast->value, mod);
            if (value == nullptr)
                return nullptr;
            auto *bytes = builder_.CreateStructGEP(
                union_ll,
                builder_.CreateBitCast(storage, llvm::PointerType::get(builder_.getContext(), 0)),
                0U);
            builder_.CreateStore(
                value,
                builder_.CreateBitCast(bytes, llvm::PointerType::get(builder_.getContext(), 0)));
            // A member cast into a tagged union must also write the member tag,
            // exactly as the value path (`HirUnionCast` in emitExpr) does.
            // Without it `&(x as U)` produced a union whose tag stayed 0, so a
            // later `is <member>` read the wrong member for any index but 0.
            const auto *ud  = std::get_if<types::TypeUnion>(&types_.lookup(union_cast->to));
            const auto *def = ud != nullptr ? types_.lookupUnionDef(ud->def_id) : nullptr;
            if (def != nullptr && def->is_tagged && union_cast->member_index != ~0U) {
                auto *tag_type = llvm::cast<llvm::IntegerType>(union_ll->getStructElementType(1));
                auto *tag      = builder_.CreateStructGEP(union_ll, storage, 1U);
                auto *tag_val  = llvm::ConstantInt::get(tag_type, union_cast->member_index);
                builder_.CreateStore(tag_val, tag);
            }
            return storage;
        }
    }
    // Not directly addressable (e.g. a call result or literal): spill the value
    // into a temporary so its address can be taken.
    auto *value = emitExpr(id, mod);
    if (!value)
        return nullptr;
    auto *spill = emitHoistedAlloca(value->getType());
    builder_.CreateStore(value, spill);
    return spill;
}

llvm::Value *CodeGenEmit::emitIndexAddr(const hir::HirIndex &idx, const hir::HirModule &mod) {
    const auto emitBoundsCheck = [&](llvm::Value *index, llvm::Value *length) {
        if (idx.safety != hir::HirSafetyMode::RequiredCheck)
            return true;
        auto *insert_block = builder_.GetInsertBlock();
        if (insert_block == nullptr || insert_block->getParent() == nullptr)
            return false;
        auto *i64_type = llvm::Type::getInt64Ty(builder_.getContext());
        auto *wide_index = builder_.CreateZExtOrTrunc(index, i64_type);
        auto *in_bounds = builder_.CreateICmpULT(wide_index, length, "index.in.bounds");
        auto *function = insert_block->getParent();
        auto *valid_block = llvm::BasicBlock::Create(builder_.getContext(), "index.valid", function);
        auto *panic_block = llvm::BasicBlock::Create(builder_.getContext(), "index.panic", function);
        builder_.CreateCondBr(in_bounds, valid_block, panic_block);
        builder_.SetInsertPoint(panic_block);
        hir::HirRuntimePanic panic;
        panic.code = diagnostics::err::IndexOutOfBounds;
        (void)emitRuntimePanic(panic);
        builder_.SetInsertPoint(valid_block);
        return true;
    };

    // A slice is a `{ *T, i64 }` aggregate: index through its data pointer.
    if (idx.obj_type && types_.kindOf(idx.obj_type) == types::TypeKind::Slice) {
        auto *aggregate = emitExpr(idx.object, mod);
        auto *index_val = emitExpr(idx.index, mod);
        if (!aggregate || !index_val)
            return nullptr;
        auto *length = builder_.CreateExtractValue(aggregate, {1U});
        if (!emitBoundsCheck(index_val, length))
            return nullptr;
        auto *data = builder_.CreateExtractValue(aggregate, {0U});
        return builder_.CreateGEP(typeGen_.lower(idx.type), data, index_val);
    }

    llvm::Value *addr = nullptr;
    if (idx.is_array) {
        addr = emitAddrOf(idx.object, mod);
    } else {
        addr = emitExpr(idx.object, mod);
    }

    if (!addr)
        return nullptr;

    auto *index_val = emitExpr(idx.index, mod);
    if (!index_val)
        return nullptr;

    if (idx.is_array) {
        const auto *array = std::get_if<types::TypeArray>(&types_.lookup(idx.obj_type));
        if (array == nullptr)
            return nullptr;
        auto *length = llvm::ConstantInt::get(llvm::Type::getInt64Ty(builder_.getContext()),
                                              array->count);
        if (!emitBoundsCheck(index_val, length))
            return nullptr;
        llvm::Value *zero = builder_.getInt32(0);
        auto *arr_type    = typeGen_.lower(idx.obj_type);
        return builder_.CreateGEP(arr_type, addr, {zero, index_val});
    } else {
        auto *elem_type = typeGen_.lower(idx.type);
        return builder_.CreateGEP(elem_type, addr, index_val);
    }
}

llvm::Value *CodeGenEmit::emitFieldAddr(const hir::HirField &field, const hir::HirModule &mod) {
    llvm::Value *base = emitAddrOf(field.object, mod);
    if (!base) {
        // Fall back to spilling the aggregate value so its fields can be addressed.
        auto *value = emitExpr(field.object, mod);
        if (!value)
            return nullptr;
        auto *spill = emitHoistedAlloca(value->getType());
        builder_.CreateStore(value, spill);
        base = spill;
    }
    return builder_.CreateStructGEP(typeGen_.lower(field.object_type), base, field.index);
}

llvm::Value *CodeGenEmit::emitLValueAddr(hir::HirExprId target_id, const hir::HirModule &mod) {
    auto &expr = mod.getExpr(target_id);
    return hir::visitExpr(
        expr,
        common::overloaded{
            [&](const hir::HirVar &var) -> llvm::Value * { return emitVarAddr(var); },
            [&](const hir::HirExternalGlobalAddr &) -> llvm::Value * {
                return emitExpr(target_id, mod);
            },
            [&](const hir::HirSlotAddr &s) -> llvm::Value * {
                if (s.slot >= slots_.size())
                    return nullptr;
                return slots_[s.slot];
            },
            [&](const hir::HirIndex &idx) -> llvm::Value * { return emitIndexAddr(idx, mod); },
            [&](const hir::HirField &field) -> llvm::Value * { return emitFieldAddr(field, mod); },
            [&](const hir::HirUnary &un) -> llvm::Value * {
                if (un.op == hir::HirUnaryOp::Deref) {
                    return emitExpr(un.operand, mod);
                }
                return nullptr;
            },
            [](const auto &) -> llvm::Value * { return nullptr; }});
}

} // namespace zith::codegen
