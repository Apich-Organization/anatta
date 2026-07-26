#include "FixedPointLoop.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/IRBuilder.h"

namespace anatta {

std::optional<LoopStrideInfo> FixedPointLoopReducer::analyzeLoopStride(llvm::PHINode *PN) {
  if (!PN || PN->getNumIncomingValues() != 2) return std::nullopt;

  llvm::Value *InitVal = nullptr;
  llvm::Instruction *StepInst = nullptr;

  for (unsigned i = 0; i < 2; ++i) {
    llvm::Value *Inc = PN->getIncomingValue(i);
    if (auto *I = llvm::dyn_cast<llvm::Instruction>(Inc)) {
      if (I->getOpcode() == llvm::Instruction::Add && (I->getOperand(0) == PN || I->getOperand(1) == PN)) {
        StepInst = I;
      } else {
        InitVal = Inc;
      }
    } else {
      InitVal = Inc;
    }
  }

  if (!InitVal || !StepInst) return std::nullopt;

  // Extract constant delta step
  llvm::Value *StepOp = (StepInst->getOperand(0) == PN) ? StepInst->getOperand(1) : StepInst->getOperand(0);
  auto *CI = llvm::dyn_cast<llvm::ConstantInt>(StepOp);
  if (!CI) return std::nullopt;

  int64_t StepVal = CI->getSExtValue();

  LoopStrideInfo Info;
  Info.InductionVar = PN;
  Info.StepValue = StepVal;
  Info.TripCount = 0; // Dynamic or analytical
  Info.InitialValue = InitVal;

  return Info;
}

llvm::Value *FixedPointLoopReducer::reduceToClosedForm(const LoopStrideInfo &Info, llvm::Instruction *InsertBefore) {
  llvm::IRBuilder<> Builder(InsertBefore);
  if (Info.TripCount > 0) {
    llvm::Value *TotalOffset = Builder.getInt64(Info.TripCount * Info.StepValue);
    if (Info.InitialValue->getType()->isIntegerTy()) {
      return Builder.CreateAdd(Info.InitialValue, Builder.CreateIntCast(TotalOffset, Info.InitialValue->getType(), true));
    }
  }
  return nullptr;
}

} // namespace anatta
