#include "codegen-emit.hpp"

#include "llvm/IR/CallingConv.h"

#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>

namespace zith::codegen {

namespace {

/// True when `value` is, or is built from, the address of a stack allocation in
/// `fn`. A state transition that forwards such a pointer cannot use `musttail`:
/// the callee is free to reuse the caller's frame, so the storage the pointer
/// refers to (a `dyn`/`opaque` spill, a `&local`, or a slice of a local) is
/// clobbered before the callee reads it. Loads are treated as opaque, so an
/// ordinary slice/pointer forwarded from a parameter slot does not trip the
/// check and keeps the constant-stack `musttail` path.
bool referencesFrameStorage(llvm::Value *value, const llvm::Function *fn) {
    llvm::SmallPtrSet<llvm::Value *, 16> seen;
    llvm::SmallVector<llvm::Value *, 16> worklist;
    worklist.push_back(value);
    while (!worklist.empty()) {
        llvm::Value *current = worklist.pop_back_val();
        if (current == nullptr || !seen.insert(current).second)
            continue;
        if (auto *alloca = llvm::dyn_cast<llvm::AllocaInst>(current)) {
            if (alloca->getFunction() == fn)
                return true;
            continue;
        }
        // A load from a frame slot is only frame-relative when what was stored
        // there points into the frame. Follow the stores into that slot so a
        // `dyn`/`opaque` round-tripped through a local still trips the check,
        // while a slice/pointer parameter forwarded from an ancestor frame does
        // not (the stored value's own pointer is not an alloca in `fn`).
        if (auto *load = llvm::dyn_cast<llvm::LoadInst>(current)) {
            auto *slot =
                llvm::dyn_cast<llvm::AllocaInst>(load->getPointerOperand()->stripPointerCasts());
            if (slot != nullptr && slot->getFunction() == fn) {
                for (llvm::User *user : slot->users()) {
                    auto *store = llvm::dyn_cast<llvm::StoreInst>(user);
                    if (store != nullptr && store->getPointerOperand()->stripPointerCasts() == slot)
                        worklist.push_back(store->getValueOperand());
                }
            }
            continue;
        }
        if (auto *inst = llvm::dyn_cast<llvm::Instruction>(current)) {
            for (llvm::Value *operand : inst->operands()) {
                if (operand != nullptr)
                    worklist.push_back(operand);
            }
        }
    }
    return false;
}

/// `musttail` is only sound when no argument (or the callee) points into the
/// caller's frame. Otherwise the tail call still carries the tail calling
/// convention but keeps the frame alive across the call.
bool tailCallEscapesFrame(llvm::Value *callee, llvm::ArrayRef<llvm::Value *> args,
                          const llvm::Function *fn) {
    if (callee != nullptr && referencesFrameStorage(callee, fn))
        return true;
    for (llvm::Value *arg : args) {
        if (arg != nullptr && referencesFrameStorage(arg, fn))
            return true;
    }
    return false;
}

} // namespace

llvm::Value *CodeGenEmit::emitBody(const hir::HirFunction &fn, const hir::HirModule &mod) {
    if (!fn.hasBody)
        return nullptr;
    if (!blocks_ || blocks_->empty())
        return nullptr;

    llvm::Value *last = nullptr;
    for (size_t i = 0; i < fn.blocks.size(); i++) {
        auto &block  = fn.blocks[i];
        auto *llvmBB = (*blocks_)[i];
        builder_.SetInsertPoint(llvmBB);
        emittedValues_.clear();

        for (auto inst_id : block.insts) {
            last = emitExpr(inst_id, mod);
            if (failedEmission_)
                return nullptr;
        }
        if (block.terminator != hir::kInvalidHirExpr) {
            emitExpr(block.terminator, mod);
        }
    }
    return last;
}

llvm::Value *CodeGenEmit::emitStateTailCall(const hir::HirStateTailCall &tail,
                                            const hir::HirModule &mod) {
    if (tail.call.resolved_fn == hir::kInvalidHirFunction &&
        tail.call.callee != hir::kInvalidHirExpr) {
        const auto *lowered = std::get_if<types::TypeFn>(&types_.lookup(tail.call.fn_type));
        if (lowered == nullptr)
            return nullptr;
        llvm::SmallVector<llvm::Type *, 8> param_types;
        for (size_t index = 0; index < lowered->param_count; ++index)
            param_types.push_back(typeGen_.lower(lowered->params[index]));
        auto *fn_type = llvm::FunctionType::get(typeGen_.lower(lowered->ret), param_types, false);
        llvm::SmallVector<llvm::Value *, 8> args;
        for (const auto arg_id : tail.call.args) {
            auto *value = emitExpr(arg_id, mod);
            if (value == nullptr)
                return nullptr;
            args.push_back(value);
        }
        auto *callee     = emitExpr(tail.call.callee, mod);
        auto *block      = builder_.GetInsertBlock();
        auto *current_fn = block != nullptr ? block->getParent() : nullptr;
        if (callee == nullptr || current_fn == nullptr || args.size() != param_types.size() ||
            fn_type->getReturnType() != current_fn->getReturnType())
            return nullptr;
        auto *pointer_type = llvm::PointerType::get(builder_.getContext(),
                                                    callee->getType()->getPointerAddressSpace());
        if (callee->getType() != pointer_type)
            callee = builder_.CreateBitCast(callee, pointer_type);
        auto *call = builder_.CreateCall(fn_type, callee, args);
        call->setCallingConv(llvm::CallingConv::Tail);
        // A `dyn`/`opaque` argument built in this frame points at a frame-local
        // spill. `musttail` would let the callee reuse this frame and clobber
        // it, so fall back to a plain tailcc call that keeps the frame alive.
        call->setTailCallKind(tailCallEscapesFrame(callee, args, current_fn)
                                  ? llvm::CallInst::TCK_None
                                  : llvm::CallInst::TCK_MustTail);
        if (fn_type->getReturnType()->isVoidTy())
            return builder_.CreateRetVoid();
        return builder_.CreateRet(call);
    }
    if (tail.call.resolved_fn == hir::kInvalidHirFunction ||
        tail.call.callee != hir::kInvalidHirExpr)
        return nullptr;

    llvm::Function *fn = nullptr;
    for (size_t i = 0; i < mod.getFnCount(); ++i) {
        if (static_cast<hir::HirFunctionId>(i) != tail.call.resolved_fn)
            continue;
        const auto name = interner_.lookup(mod.getFn(i).name);
        fn              = module_->getFunction(llvm::StringRef(name.data(), name.size()));
        break;
    }
    if (fn == nullptr)
        return nullptr;

    llvm::SmallVector<llvm::Value *, 8> args;
    for (auto arg_id : tail.call.args) {
        auto *value = emitExpr(arg_id, mod);
        if (value == nullptr)
            return nullptr;
        args.push_back(value);
    }

    const auto *current = builder_.GetInsertBlock();
    if (current == nullptr || (!current->empty() && current->back().isTerminator()) ||
        fn->arg_size() != args.size() || fn->isVarArg()) {
        return nullptr;
    }

    const auto *current_fn = current->getParent();
    if (current_fn == nullptr || fn->getReturnType() != current_fn->getReturnType()) {
        return nullptr;
    }

    auto *call = builder_.CreateCall(fn, args);
    // See the indirect path above: a frame-local `dyn`/`opaque` argument makes
    // `musttail` unsound because the callee reuses the caller's frame.
    call->setTailCallKind(tailCallEscapesFrame(fn, args, current_fn)
                              ? llvm::CallInst::TCK_None
                              : llvm::CallInst::TCK_MustTail);
    call->setCallingConv(llvm::CallingConv::Tail);
    if (fn->getReturnType()->isVoidTy())
        return builder_.CreateRetVoid();
    return builder_.CreateRet(call);
}

llvm::Value *CodeGenEmit::emitCleanup(const hir::HirCleanup &cleanup, const hir::HirModule &mod) {
    llvm::Value *last = nullptr;
    for (const auto expr_id : cleanup.exprs) {
        auto *value = emitExpr(expr_id, mod);
        if (value != nullptr)
            last = value;
    }
    return last;
}

void CodeGenEmit::registerParams(const hir::HirFunction &fn, llvm::Function *llvmFn,
                                 const hir::HirModule &mod) {
    auto argIt = llvmFn->arg_begin();
    for (size_t i = 0; i < fn.param_names.size() && argIt != llvmFn->arg_end(); i++, ++argIt) {
        auto paramName = interner_.lookup(fn.param_names[i]);
        argIt->setName(llvm::StringRef(paramName.data(), paramName.size()));
        if (i < fn.param_slots.size()) {
            const auto *slotAttrs =
                mod.attrs().trySlot(static_cast<hir::HirSlotId>(fn.param_slots[i]));
            const bool borrow_attr =
                slotAttrs != nullptr && (slotAttrs->ownership == hir::HirOwnership::Lend ||
                                         slotAttrs->ownership == hir::HirOwnership::View);
            const bool is_pointer = argIt->getType()->isPointerTy();
            // Borrow facts only apply when the ABI passed a pointer for this
            // parameter. Generic/interface arguments can be by-value aggregates
            // with a residual qualifier; applying readonly/nocapture there is an
            // LLVM type error.
            if (borrow_attr && is_pointer) {
                argIt->addAttr(llvm::Attribute::get(argIt->getContext(), "nocapture"));
                if (slotAttrs->ownership == hir::HirOwnership::View)
                    argIt->addAttr(llvm::Attribute::ReadOnly);
            }
        }
        auto *slot = builder_.CreateAlloca(argIt->getType(), nullptr,
                                           llvm::StringRef(paramName.data(), paramName.size()));
        builder_.CreateStore(&*argIt, slot);
        namedValues_[paramName] = {slot, argIt->getType(), true};
    }
}

llvm::Value *CodeGenEmit::emitRet(const hir::HirRet &ret, const hir::HirModule &mod) {
    if (ret.value == hir::kInvalidHirExpr) {
        // A value-less return in a non-void function can only appear in an
        // unreachable block: sema rejects a genuine fall-through, so the
        // implicit-return path only produces this shape after every path in
        // the trailing block has already terminated. Emit `unreachable`
        // instead of `ret void`, which the LLVM verifier rejects in a
        // value-returning function. This matches the unterminated-block
        // fallback in `CodeGen::emitFunction`.
        llvm::BasicBlock *block = builder_.GetInsertBlock();
        llvm::Function *fn     = block != nullptr ? block->getParent() : nullptr;
        if (fn != nullptr && !fn->getReturnType()->isVoidTy())
            return builder_.CreateUnreachable();
        return builder_.CreateRetVoid();
    }
    // The implicit-return path lowers the trailing expression both as an
    // instruction and as the Ret value. Reuse the value produced earlier in the
    // same block when available; the block-scoped cache avoids re-evaluating
    // calls while never reusing values from a different CFG edge.
    auto *val = emitExpr(ret.value, mod);
    if (!val)
        return nullptr;
    const llvm::BasicBlock *block = builder_.GetInsertBlock();
    const llvm::Function *fn      = block != nullptr ? block->getParent() : nullptr;
    if (fn != nullptr && fn->getReturnType()->isVoidTy())
        return builder_.CreateRetVoid();
    return builder_.CreateRet(val);
}

llvm::Value *CodeGenEmit::emitJump(const hir::HirJump &jump, const hir::HirModule &mod) {
    (void)mod;
    if (!blocks_ || jump.target >= blocks_->size())
        return nullptr;
    auto *target = (*blocks_)[jump.target];
    // Ordinary jumps are terminator-only edges between lowered CFG blocks.
    return builder_.CreateBr(target);
}

llvm::Value *CodeGenEmit::emitBranch(const hir::HirBranch &branch, const hir::HirModule &mod) {
    if (!blocks_ || branch.then_block >= blocks_->size() || branch.else_block >= blocks_->size())
        return nullptr;
    auto *condVal = emitExpr(branch.cond, mod);
    if (!condVal)
        return nullptr;
    auto *thenBB = (*blocks_)[branch.then_block];
    auto *elseBB = (*blocks_)[branch.else_block];
    return builder_.CreateCondBr(condVal, thenBB, elseBB);
}

llvm::Value *CodeGenEmit::emitVarAddr(const hir::HirVar &var) {
    auto name = interner_.lookup(var.name);
    auto *nv  = namedValues_.get(name);
    if (nv)
        return nv->value;
    if (module_ != nullptr) {
        if (auto *fn = module_->getFunction(llvm::StringRef(name.data(), name.size())))
            return fn;
    }
    return nullptr;
}

} // namespace zith::codegen
