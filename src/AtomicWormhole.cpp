#include "AtomicWormhole.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/IntrinsicInst.h"

namespace anatta {

void AtomicWormholeAnalyzer::analyzeFunction(llvm::Function &F) {
  AtomicBarriers.clear();
  EffectChainInsts.clear();

  for (auto &BB : F) {
    for (auto &I : BB) {
      if (I.isAtomic() || llvm::isa<llvm::FenceInst>(&I) || llvm::isa<llvm::AtomicRMWInst>(&I) || llvm::isa<llvm::AtomicCmpXchgInst>(&I)) {
        AtomicBarriers.insert(&I);
        EffectChainInsts.insert(&I);
      } else if (auto *CB = llvm::dyn_cast<llvm::CallBase>(&I)) {
        // Syscalls, thread clones, external functions
        EffectChainInsts.insert(&I);
      } else if (auto *LI = llvm::dyn_cast<llvm::LoadInst>(&I)) {
        if (LI->isVolatile() || LI->isAtomic()) {
          EffectChainInsts.insert(&I);
        }
      } else if (auto *SI = llvm::dyn_cast<llvm::StoreInst>(&I)) {
        if (SI->isVolatile() || SI->isAtomic()) {
          EffectChainInsts.insert(&I);
        }
      }
    }
  }
}

bool AtomicWormholeAnalyzer::isAtomicWormhole(llvm::Instruction *I) const {
  return AtomicBarriers.contains(I);
}

bool AtomicWormholeAnalyzer::isEffectBarrier(llvm::Instruction *I) const {
  return EffectChainInsts.contains(I);
}

} // namespace anatta
