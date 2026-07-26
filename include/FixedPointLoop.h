#ifndef ANATTA_FIXED_POINT_LOOP_H
#define ANATTA_FIXED_POINT_LOOP_H

#include "llvm/IR/Instructions.h"
#include "llvm/IR/CFG.h"
#include "llvm/Analysis/LoopInfo.h"
#include <optional>
#include <cstdint>

namespace anatta {

/**
 * ============================================================================
 * FIXED-POINT LOOP ALGEBRAIC REDUCTION (\text{FIX})
 * ============================================================================
 * Imperative Loop Representation:
 *   while (cond(x)) { x = x + \Delta }
 *
 * Lifted Higher-Order Fixed-Point Node:
 *   X_{final} = \text{FixedPoint}(X_0, \text{Cond}, \text{Step})
 *
 * Closed-Form Algebraic Reduction Axiom:
 *   If \text{Step}(x) = x + \Delta \land \text{Iterations} = N,
 *   Then \text{Eval}(\text{FixedPoint}) \equiv x_0 + N \times \Delta
 * ============================================================================
 */

struct LoopStrideInfo {
  llvm::PHINode *InductionVar;
  int64_t StepValue;
  uint64_t TripCount;
  llvm::Value *InitialValue;
};

class FixedPointLoopReducer {
public:
  static std::optional<LoopStrideInfo> analyzeLoopStride(llvm::PHINode *PN);
  static llvm::Value *reduceToClosedForm(const LoopStrideInfo &Info, llvm::Instruction *InsertBefore);
};

} // namespace anatta

#endif // ANATTA_FIXED_POINT_LOOP_H
