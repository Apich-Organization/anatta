#include "AlgebraicPass.h"
#include "AlgebraicAnalysis.h"
#include "AtomicWormhole.h"
#include "FixedPointLoop.h"
#include "llvm/IR/Dominators.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/CFG.h"
#include "llvm/Support/raw_ostream.h"

namespace anatta {

static bool hasEffectBarrierOnAnyPath(llvm::Instruction *PhysInst, llvm::Instruction *TargetInst, const AtomicWormholeAnalyzer &AtomicAnalyzer) {
  llvm::BasicBlock *PhysBB = PhysInst->getParent();
  llvm::BasicBlock *TargetBB = TargetInst->getParent();

  // 1. Same BasicBlock Scenario
  if (PhysBB == TargetBB) {
    for (auto *It = PhysInst->getNextNode(); It && It != TargetInst; It = It->getNextNode()) {
      if (AtomicAnalyzer.isEffectBarrier(It)) {
        return true;
      }
    }
    return false;
  }

  // 2. Cross-BasicBlock Scenario
  // Step 2a: Check instructions in PhysBB after PhysInst
  for (auto *It = PhysInst->getNextNode(); It; It = It->getNextNode()) {
    if (AtomicAnalyzer.isEffectBarrier(It)) {
      return true;
    }
  }

  // Step 2b: Check instructions in TargetBB before TargetInst
  for (auto *It = &TargetBB->front(); It && It != TargetInst; It = It->getNextNode()) {
    if (AtomicAnalyzer.isEffectBarrier(It)) {
      return true;
    }
  }

  // Step 2c: BFS Backwards Worklist traversal from TargetBB predecessors up to PhysBB
  std::unordered_set<llvm::BasicBlock *> Visited;
  std::vector<llvm::BasicBlock *> Worklist;

  for (auto *Pred : llvm::predecessors(TargetBB)) {
    if (Pred != PhysBB) {
      Worklist.push_back(Pred);
    }
  }

  while (!Worklist.empty()) {
    llvm::BasicBlock *Curr = Worklist.back();
    Worklist.pop_back();

    if (Visited.contains(Curr) || Curr == PhysBB) {
      continue;
    }
    Visited.insert(Curr);

    // If backward search visits TargetBB again via a loop backedge, scan instructions after TargetInst
    if (Curr == TargetBB) {
      for (auto *It = TargetInst->getNextNode(); It; It = It->getNextNode()) {
        if (AtomicAnalyzer.isEffectBarrier(It)) {
          return true;
        }
      }
      continue;
    }

    // Scan all instructions in the intermediate basic block
    for (auto &I : *Curr) {
      if (AtomicAnalyzer.isEffectBarrier(&I)) {
        return true;
      }
    }

    // Push predecessors into worklist
    for (auto *Pred : llvm::predecessors(Curr)) {
      if (!Visited.contains(Pred) && Pred != PhysBB) {
        Worklist.push_back(Pred);
      }
    }
  }

  return false;
}

llvm::PreservedAnalyses AlgebraicReductionPass::run(llvm::Function &F, llvm::FunctionAnalysisManager &FAM) {
  if (F.isDeclaration()) {
    return llvm::PreservedAnalyses::all();
  }

  // Fetch DominatorTree analysis for dominance verification
  auto &DT = FAM.getResult<llvm::DominatorTreeAnalysis>(F);

  AtomicWormholeAnalyzer AtomicAnalyzer;
  AtomicAnalyzer.analyzeFunction(F);

  EquivalenceRegistry Registry;
  std::unordered_map<llvm::Value *, ExpressionNodePtr> Memo;
  std::vector<llvm::Instruction *> DeadInstructions;

  bool Changed = false;

  for (auto &BB : F) {
    for (auto &I : BB) {
      // Do not attempt to reduce atomic barriers or effect boundary instructions
      if (AtomicAnalyzer.isEffectBarrier(&I)) {
        continue;
      }

      // 3. Fixed-Point Loop Reduction: Reduce PHI induction variables to closed-form math
      if (auto *PN = llvm::dyn_cast<llvm::PHINode>(&I)) {
        if (auto LoopInfoOpt = FixedPointLoopReducer::analyzeLoopStride(PN)) {
          if (llvm::Value *ClosedForm = FixedPointLoopReducer::reduceToClosedForm(*LoopInfoOpt, &I)) {
            I.replaceAllUsesWith(ClosedForm);
            DeadInstructions.push_back(&I);
            Changed = true;
            continue;
          }
        }
      }

      // Check if instruction is a pure mathematical operator or Monadic Load
      if (I.isBinaryOp() || I.isCast() || llvm::isa<llvm::GetElementPtrInst>(&I) || I.isUnaryOp() || llvm::isa<llvm::ICmpInst>(&I) || llvm::isa<llvm::FCmpInst>(&I) || llvm::isa<llvm::SelectInst>(&I) || llvm::isa<llvm::LoadInst>(&I)) {
        
        // 1. Monadic Store-to-Load Forwarding Algebra: Read(Write(M, P, V), P) => V
        if (auto *LI = llvm::dyn_cast<llvm::LoadInst>(&I)) {
          if (!LI->isVolatile() && !LI->isAtomic()) {
            llvm::Value *Ptr = LI->getPointerOperand();
            const auto &DL = F.getParent()->getDataLayout();
            uint64_t LoadSize = DL.getTypeStoreSize(LI->getType());

            // Search backwards in basic block for matching store
            for (auto *It = I.getPrevNode(); It; It = It->getPrevNode()) {
              if (AtomicAnalyzer.isEffectBarrier(It)) break;
              if (auto *SI = llvm::dyn_cast<llvm::StoreInst>(It)) {
                if (!SI->isVolatile() && !SI->isAtomic()) {
                  llvm::Value *StorePtr = SI->getPointerOperand();
                  uint64_t StoreSize = DL.getTypeStoreSize(SI->getValueOperand()->getType());

                  AlgebraicAliasResult AliasRes = analyzeAlgebraicAlias(StorePtr, StoreSize, Ptr, LoadSize);

                  if (AliasRes == AlgebraicAliasResult::MustAlias) {
                    // Algebraic Proof MustAlias & Type Safety Check: Read(Write(M, P, V), P) => V
                    if (SI->getValueOperand()->getType() == LI->getType()) {
                      I.replaceAllUsesWith(SI->getValueOperand());
                      DeadInstructions.push_back(&I);
                      Changed = true;
                      break;
                    }
                  } else if (AliasRes == AlgebraicAliasResult::MayAlias) {
                    // Potential memory write overwrite: stop backward forwarding to preserve safety!
                    break;
                  }
                  // NoAlias: safely continue backward search
                }
              }
            }
            if (Changed) continue;
          }
        }

        // 2. Expand Value to pure expression DAG
        ExpressionNodePtr ExprNode = expandValue(&I, Memo);
        if (!ExprNode || (ExprNode->Kind != NodeKind::PureOperator && ExprNode->Kind != NodeKind::MonadicMemoryRead)) {
          continue;
        }

        // 3. Query equivalence class registry for all candidate isomorphic subtrees
        auto Candidates = Registry.findEquivalences(ExprNode);

        bool Replaced = false;
        bool IsPureArithmetic = !llvm::isa<llvm::LoadInst>(&I) && !llvm::isa<llvm::StoreInst>(&I);

        for (const auto &[EquivalentNode, PhysicalValue] : Candidates) {
          if (PhysicalValue && PhysicalValue != &I && PhysicalValue->getType() == I.getType()) {
            auto *PhysInst = llvm::dyn_cast<llvm::Instruction>(PhysicalValue);

            if (PhysInst && DT.dominates(PhysInst, &I)) {
              // Pure arithmetic is immune to memory barriers, state-sensitive ops require topological barrier isolation
              if (IsPureArithmetic || !hasEffectBarrierOnAnyPath(PhysInst, &I, AtomicAnalyzer)) {
                // Intersect IR flags to prevent poison flag induction
                PhysInst->andIRFlags(&I);

                I.replaceAllUsesWith(PhysicalValue);
                DeadInstructions.push_back(&I);
                Changed = true;
                Replaced = true;
                break;
              }
            }
          }
        }

        // 4. If not replaced by any dominating physical slot, register I as a new candidate slot
        if (!Replaced) {
          Registry.registerEquivalence(ExprNode, &I);
        }
      }
    }
  }

  // 5. Safely eliminate dead instructions devoid of variable representations
  for (llvm::Instruction *I : DeadInstructions) {
    I->eraseFromParent();
  }

  return Changed ? llvm::PreservedAnalyses::none() : llvm::PreservedAnalyses::all();
}

} // namespace anatta
