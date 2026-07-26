#ifndef ANATTA_ALGEBRAIC_ANALYSIS_H
#ifndef ANATTA_ALGEBRAIC_ANALYSIS_H_DEF
#define ANATTA_ALGEBRAIC_ANALYSIS_H_DEF

#include "llvm/IR/Value.h"
#include "llvm/IR/Instruction.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Function.h"
#include "llvm/Support/raw_ostream.h"

#include <memory>
#include <vector>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <optional>
#include <cstdint>

namespace anatta {

/**
 * ============================================================================
 * FORMAL MATHEMATICAL DEFINITION: ALGEBRAIC EXPRESSION NODE & E-CLASS
 * ============================================================================
 * Let V be the set of LLVM IR values, and O be the set of pure binary/unary operators.
 * An Algebraic Expression Graph (AEG) is defined as a directed acyclic graph G = (N, E):
 *
 * 1. Node Classification:
 *    N = N_const \cup N_pure \cup N_loop \cup N_opaque
 *    - N_const: Immutable constants (c \in \mathbb{R} \cup \mathbb{Z})
 *    - N_pure: Pure mathematical operations f(x_1, \dots, x_k) where f is referentially transparent:
 *              \forall x, \text{Eval}(f(x)) = \text{Eval}(f(x)) \land \text{SideEffect}(f) = \emptyset
 *    - N_loop: Fixed-point reduction nodes \text{FIX}(cond, step, x_0) representing recursive loops
 *    - N_opaque: Non-deterministic / side-effect boundaries (syscalls, volatile reads, thread barriers)
 *
 * 2. Structural Isomorphism Invariant (\equiv):
 *    T_1 \equiv T_2 \iff \text{Opcode}(T_1) = \text{Opcode}(T_2) \land 
 *                        |Children(T_1)| = |Children(T_2)| \land 
 *                        \forall i \in [0, |Children(T_1)|), Children(T_1)[i] \equiv Children(T_2)[i]
 *
 * 3. Monadic Memory Model Mapping (M: Address -> Value):
 *    - Read(M, p) \implies v
 *    - Write(M, p, v) \implies M' where M'(a) = v if a = p else M(a)
 * ============================================================================
 */

enum class NodeKind {
  Constant,
  PureOperator,
  LoopFixedPoint,
  OpaqueBoundary,
  EffectToken,
  MonadicMemoryRead,
  MonadicMemoryWrite,
  MonadicMemoryToken
};

enum class AlgebraicAliasResult {
  MustAlias,
  NoAlias,
  MayAlias
};

struct PointerDecomposition {
  llvm::Value *Base{nullptr};
  int64_t StaticOffset{0};
};

PointerDecomposition decomposePointer(llvm::Value *Ptr);
AlgebraicAliasResult analyzeAlgebraicAlias(llvm::Value *P1, uint64_t Size1, llvm::Value *P2, uint64_t Size2);

struct ExpressionNode;
using ExpressionNodePtr = std::shared_ptr<ExpressionNode>;

struct ExpressionNode {
  NodeKind Kind;
  unsigned Opcode; // LLVM Instruction opcode or custom tag
  llvm::Value *AssociatedValue;
  llvm::Value *PointerBase{nullptr};
  int64_t PointerOffset{0};
  std::vector<ExpressionNodePtr> Children;
  uint64_t CachedHash{0};

  ExpressionNode(NodeKind K, unsigned Op, llvm::Value *V = nullptr)
      : Kind(K), Opcode(Op), AssociatedValue(V) {}

  uint64_t computeHash();
};

/**
 * @brief Checks topological and semantic equivalence between two expression subtrees.
 * 
 * Formal Proof Axiom:
 *   IsIsomorphic(A, B) = True => Eval(A) == Eval(B) in pure arithmetic domains.
 */
bool isIsomorphic(const ExpressionNodePtr &A, const ExpressionNodePtr &B);

/**
 * @brief Traverses LLVM IR SSA value hierarchy and converts it into a pure algebraic Expression Tree.
 * 
 * Symbolic Substitution Transformation:
 *   Let v = inst(a, b). Then ExpandValue(v) = PureOp(inst.opcode, ExpandValue(a), ExpandValue(b))
 */
ExpressionNodePtr expandValue(llvm::Value *V, std::unordered_map<llvm::Value *, ExpressionNodePtr> &Memo);

/**
 * @brief E-Class Equivalence Registry for Expression Factorization and Subtree Hoisting.
 */
class EquivalenceRegistry {
public:
  std::vector<std::pair<ExpressionNodePtr, llvm::Value *>> findEquivalences(const ExpressionNodePtr &Node);
  void registerEquivalence(const ExpressionNodePtr &Node, llvm::Value *Val);
  void clear() { Registry.clear(); }

private:
  std::unordered_multimap<uint64_t, std::pair<ExpressionNodePtr, llvm::Value *>> Registry;
};

} // namespace anatta

#endif // ANATTA_ALGEBRAIC_ANALYSIS_H_DEF
#endif // ANATTA_ALGEBRAIC_ANALYSIS_H
