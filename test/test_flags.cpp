#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>
#include <iostream>

using namespace llvm;

int main() {
    LLVMContext Ctx;
    Type *I32 = Type::getInt32Ty(Ctx);
    Type *Ptr = PointerType::getUnqual(Ctx);
    Module M("test", Ctx);
    Function *F = Function::Create(FunctionType::get(Type::getVoidTy(Ctx), false), GlobalValue::ExternalLinkage, "f", &M);
    BasicBlock *BB = BasicBlock::Create(Ctx, "entry", F);
    IRBuilder<> Builder(BB);
    
    Value *Base = Argument::Create(Ptr, "base", F);
    Value *Idx = Argument::Create(I32, "idx", F);
    
    auto *Gep1 = cast<GetElementPtrInst>(Builder.CreateGEP(I32, Base, Idx));
    Gep1->setIsInBounds(true);
    
    auto *Gep2 = cast<GetElementPtrInst>(Builder.CreateGEP(I32, Base, Idx));
    Gep2->setIsInBounds(false);
    
    Gep1->andIRFlags(Gep2);
    
    std::cout << "Gep1 inbounds after andIRFlags: " << Gep1->isInBounds() << "\n";
    return 0;
}
