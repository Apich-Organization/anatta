#ifndef ANATTA_ATOMIC_WORMHOLE_H
#define ANATTA_ATOMIC_WORMHOLE_H

#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Function.h"
#include <vector>
#include <unordered_set>
#include <memory>

namespace anatta {

/**
 * ============================================================================
 * CONCURRENCY TOPOLOGY & EFFECT TOKEN CHAIN MATHEMATICAL SPECIFICATION
 * ============================================================================
 * 1. Side-Effect Sequential Monad Chain:
 *    Let \Sigma_0 be the initial system execution state token.
 *    Each side-effecting instruction e_k (Volatile Read/Write, Syscall, Atomic RMW)
 *    consumes token \Sigma_{k-1} and yields a new token \Sigma_k:
 *    \Sigma_k = \text{StepEffect}(e_k, \Sigma_{k-1})
 *
 * 2. Atomic Wormhole / Topological Barrier Invariant:
 *    Let G_A and G_B be two concurrent subgraphs spawned by thread_fork / clone.
 *    V(G_A) \cap V(G_B) = \emptyset (No shared mutable physical memory without atomic synchronization).
 *    An Atomic Barrier B = (v_A \in G_A, v_B \in G_B) defines an explicit synchronization edge:
 *    v_A \xrightarrow{\text{Acquire-Release}} v_B
 *    The Algebraic Reduction Pass MUST NOT fold or hoist pure operations across Atomic Wormhole boundaries!
 * ============================================================================
 */

enum class EffectKind {
  VolatileMemory,
  AtomicSync,
  SyscallBoundary,
  ThreadFork
};

struct EffectToken {
  uint64_t ChainId;
  EffectKind Kind;
  llvm::Instruction *AssociatedInst;
};

class AtomicWormholeAnalyzer {
public:
  void analyzeFunction(llvm::Function &F);
  bool isAtomicWormhole(llvm::Instruction *I) const;
  bool isEffectBarrier(llvm::Instruction *I) const;

private:
  std::unordered_set<llvm::Instruction *> AtomicBarriers;
  std::unordered_set<llvm::Instruction *> EffectChainInsts;
};

} // namespace anatta

#endif // ANATTA_ATOMIC_WORMHOLE_H
