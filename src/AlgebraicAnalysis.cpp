#include "AlgebraicAnalysis.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Operator.h"
#include "llvm/Support/xxhash.h"

namespace anatta {

uint64_t ExpressionNode::computeHash() {
  if (CachedHash != 0)
    return CachedHash;

  uint64_t Hash = llvm::xxHash64(llvm::StringRef(reinterpret_cast<const char *>(&Kind), sizeof(Kind)));
  Hash ^= llvm::xxHash64(llvm::StringRef(reinterpret_cast<const char *>(&Opcode), sizeof(Opcode)));

  if (AssociatedValue && (Kind == NodeKind::Constant || Kind == NodeKind::OpaqueBoundary)) {
    // Deterministic Value Hashing for Constant / OpaqueBoundary
    if (auto *C = llvm::dyn_cast<llvm::Constant>(AssociatedValue)) {
      if (auto *CI = llvm::dyn_cast<llvm::ConstantInt>(C)) {
        uint64_t Val = CI->getZExtValue();
        Hash ^= llvm::xxHash64(llvm::StringRef(reinterpret_cast<const char *>(&Val), sizeof(Val)));
      } else if (auto *CF = llvm::dyn_cast<llvm::ConstantFP>(C)) {
        double Val = CF->getValueAPF().convertToDouble();
        Hash ^= llvm::xxHash64(llvm::StringRef(reinterpret_cast<const char *>(&Val), sizeof(Val)));
      }
    } else if (AssociatedValue->hasName()) {
      llvm::StringRef Name = AssociatedValue->getName();
      Hash ^= llvm::xxHash64(Name);
    } else {
      // Deterministic hash for unnamed opaque values: use TypeID and Subclass ID
      unsigned TypeID = static_cast<unsigned>(AssociatedValue->getType()->getTypeID());
      unsigned SubclassID = AssociatedValue->getValueID();
      Hash ^= llvm::xxHash64(llvm::StringRef(reinterpret_cast<const char *>(&TypeID), sizeof(TypeID)));
      Hash ^= llvm::xxHash64(llvm::StringRef(reinterpret_cast<const char *>(&SubclassID), sizeof(SubclassID)));
    }
  }

  for (const auto &Child : Children) {
    uint64_t ChildHash = Child->computeHash();
    Hash ^= ChildHash + 0x9e3779b9 + (Hash << 6) + (Hash >> 2);
  }

  CachedHash = Hash;
  return CachedHash;
}

bool isIsomorphic(const ExpressionNodePtr &A, const ExpressionNodePtr &B) {
  if (!A && !B) return true;
  if (!A || !B) return false;

  if (A->Kind != B->Kind || A->Opcode != B->Opcode)
    return false;

  if (A->Kind == NodeKind::Constant || A->Kind == NodeKind::OpaqueBoundary) {
    return A->AssociatedValue == B->AssociatedValue;
  }

  if (A->Kind == NodeKind::MonadicMemoryRead || A->Kind == NodeKind::MonadicMemoryWrite) {
    if (A->PointerBase != B->PointerBase)
      return false;
  }

  // If both are pure operators associated with LLVM Instructions, check instruction-specific attributes
  if (A->AssociatedValue && B->AssociatedValue &&
      llvm::isa<llvm::Instruction>(A->AssociatedValue) &&
      llvm::isa<llvm::Instruction>(B->AssociatedValue)) {

    auto *InstA = llvm::cast<llvm::Instruction>(A->AssociatedValue);
    auto *InstB = llvm::cast<llvm::Instruction>(B->AssociatedValue);

    // 1. Check CmpInst Predicates
    if (auto *CmpA = llvm::dyn_cast<llvm::CmpInst>(InstA)) {
      auto *CmpB = llvm::cast<llvm::CmpInst>(InstB);
      if (CmpA->getPredicate() != CmpB->getPredicate())
        return false;
    }

    // 2. Check GEP Source Element Types
    if (auto *GepA = llvm::dyn_cast<llvm::GetElementPtrInst>(InstA)) {
      auto *GepB = llvm::cast<llvm::GetElementPtrInst>(InstB);
      if (GepA->getSourceElementType() != GepB->getSourceElementType())
        return false;
    }

    // 3. Check Cast Target Types
    if (auto *CastA = llvm::dyn_cast<llvm::CastInst>(InstA)) {
      auto *CastB = llvm::cast<llvm::CastInst>(InstB);
      if (CastA->getDestTy() != CastB->getDestTy())
        return false;
    }
  }

  if (A->Children.size() != B->Children.size())
    return false;

  for (size_t i = 0; i < A->Children.size(); ++i) {
    if (!isIsomorphic(A->Children[i], B->Children[i]))
      return false;
  }

  return true;
}

ExpressionNodePtr expandValue(llvm::Value *V, std::unordered_map<llvm::Value *, ExpressionNodePtr> &Memo) {
  if (!V) return nullptr;

  auto It = Memo.find(V);
  if (It != Memo.end()) return It->second;

  // Cycle Protection: Set of currently visiting values to avoid stack overflow in unreachable cycles
  static thread_local std::unordered_set<llvm::Value *> VisitingStack;

  if (VisitingStack.contains(V)) {
    // Break cycle by treating visiting node as an opaque boundary
    auto Node = std::make_shared<ExpressionNode>(NodeKind::OpaqueBoundary, 0, V);
    return Node;
  }

  VisitingStack.insert(V);

  if (llvm::isa<llvm::Constant>(V)) {
    auto Node = std::make_shared<ExpressionNode>(NodeKind::Constant, 0, V);
    Memo[V] = Node;
    VisitingStack.erase(V);
    return Node;
  }

  if (auto *I = llvm::dyn_cast<llvm::Instruction>(V)) {
    // 1. Monadic Memory Write (Store) -> State Transition Node
    if (auto *SI = llvm::dyn_cast<llvm::StoreInst>(I)) {
      if (!SI->isVolatile() && !SI->isAtomic()) {
        auto Node = std::make_shared<ExpressionNode>(NodeKind::MonadicMemoryWrite, I->getOpcode(), I);
        Node->PointerBase = SI->getPointerOperand();
        Node->Children.push_back(expandValue(SI->getValueOperand(), Memo));
        Memo[V] = Node;
        VisitingStack.erase(V);
        return Node;
      }
    }

    // 2. Monadic Memory Read (Load) -> Pure Snapshot Extraction Node
    if (auto *LI = llvm::dyn_cast<llvm::LoadInst>(I)) {
      if (!LI->isVolatile() && !LI->isAtomic()) {
        auto Node = std::make_shared<ExpressionNode>(NodeKind::MonadicMemoryRead, I->getOpcode(), I);
        Node->PointerBase = LI->getPointerOperand();
        Memo[V] = Node;
        VisitingStack.erase(V);
        return Node;
      }
    }

    // Pure binary or unary operations
    if (I->isBinaryOp() || I->isCast() || llvm::isa<llvm::GetElementPtrInst>(I) || I->isUnaryOp() || llvm::isa<llvm::ICmpInst>(I) || llvm::isa<llvm::FCmpInst>(I) || llvm::isa<llvm::SelectInst>(I)) {
      auto Node = std::make_shared<ExpressionNode>(NodeKind::PureOperator, I->getOpcode(), I);
      for (unsigned i = 0; i < I->getNumOperands(); ++i) {
        Node->Children.push_back(expandValue(I->getOperand(i), Memo));
      }
      Memo[V] = Node;
      VisitingStack.erase(V);
      return Node;
    }
  }

  // Fallback to opaque boundary (volatile loads, function calls, PHI nodes, memory loads)
  auto Node = std::make_shared<ExpressionNode>(NodeKind::OpaqueBoundary, 0, V);
  Memo[V] = Node;
  VisitingStack.erase(V);
  return Node;
}

PointerDecomposition decomposePointer(llvm::Value *Ptr) {
  PointerDecomposition Result;
  Result.Base = Ptr;
  Result.StaticOffset = 0;

  if (!Ptr) return Result;

  while (auto *GEP = llvm::dyn_cast<llvm::GetElementPtrInst>(Result.Base)) {
    // Only decompose static constant offsets
    if (GEP->hasAllConstantIndices()) {
      llvm::APInt Offset(64, 0);
      const auto &DL = GEP->getModule()->getDataLayout();
      if (GEP->accumulateConstantOffset(DL, Offset)) {
        Result.StaticOffset += Offset.getSExtValue();
        Result.Base = GEP->getPointerOperand();
        continue;
      }
    }
    break;
  }

  return Result;
}

AlgebraicAliasResult analyzeAlgebraicAlias(llvm::Value *P1, uint64_t Size1, llvm::Value *P2, uint64_t Size2) {
  if (P1 == P2) {
    return AlgebraicAliasResult::MustAlias;
  }

  auto Dec1 = decomposePointer(P1);
  auto Dec2 = decomposePointer(P2);

  if (Dec1.Base && Dec2.Base && Dec1.Base == Dec2.Base) {
    if (Dec1.StaticOffset == Dec2.StaticOffset && Size1 == Size2) {
      return AlgebraicAliasResult::MustAlias;
    }
    if (Dec1.StaticOffset + (int64_t)Size1 <= Dec2.StaticOffset ||
        Dec2.StaticOffset + (int64_t)Size2 <= Dec1.StaticOffset) {
      return AlgebraicAliasResult::NoAlias;
    }
    return AlgebraicAliasResult::MayAlias;
  }

  // Distinct Alloca allocations never alias
  if (llvm::isa<llvm::AllocaInst>(Dec1.Base) && llvm::isa<llvm::AllocaInst>(Dec2.Base) && Dec1.Base != Dec2.Base) {
    return AlgebraicAliasResult::NoAlias;
  }

  return AlgebraicAliasResult::MayAlias;
}

std::vector<std::pair<ExpressionNodePtr, llvm::Value *>> EquivalenceRegistry::findEquivalences(const ExpressionNodePtr &Node) {
  std::vector<std::pair<ExpressionNodePtr, llvm::Value *>> Results;
  uint64_t Hash = Node->computeHash();
  auto Range = Registry.equal_range(Hash);

  for (auto It = Range.first; It != Range.second; ++It) {
    if (isIsomorphic(It->second.first, Node)) {
      Results.push_back(It->second);
    }
  }
  return Results;
}

void EquivalenceRegistry::registerEquivalence(const ExpressionNodePtr &Node, llvm::Value *Val) {
  uint64_t Hash = Node->computeHash();
  Registry.insert({Hash, {Node, Val}});
}

} // namespace anatta
