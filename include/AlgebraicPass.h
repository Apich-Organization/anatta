#ifndef ANATTA_ALGEBRAIC_PASS_H
#define ANATTA_ALGEBRAIC_PASS_H

#include "llvm/IR/PassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Function.h"

namespace anatta {

/**
 * ============================================================================
 * ALGEBRAIC REDUCTION PASS (LLVM 22 PASS MANAGER INTERFACE)
 * ============================================================================
 * Transformative Pipeline:
 * 1. Monadic SSA Promotion (Demote stack allocas to pure SSA values)
 * 2. Expression Tree Expansion & Symbolic Substitution
 * 3. Topological Equivalence & Subtree Factorization (E-Class Reduction)
 * 4. Effect Token Linearity Preservation & Atomic Wormhole Protection
 * 5. Physical Slot Re-materialization & Dead Code Elimination
 * ============================================================================
 */

class AlgebraicReductionPass : public llvm::PassInfoMixin<AlgebraicReductionPass> {
public:
  llvm::PreservedAnalyses run(llvm::Function &F, llvm::FunctionAnalysisManager &FAM);
};

} // namespace anatta

#endif // ANATTA_ALGEBRAIC_PASS_H
