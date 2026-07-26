#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Constants.h>
#include <iostream>

using namespace llvm;

int main() {
    LLVMContext Ctx;
    Type *I32 = Type::getInt32Ty(Ctx);
    Type *Ptr = PointerType::getUnqual(Ctx);
    
    Value *Base = UndefValue::get(Ptr);
    Value *Idx = UndefValue::get(I32);
    std::vector<Value*> Idxs = {Idx};
    
    GetElementPtrInst *Gep1 = GetElementPtrInst::Create(I32, Base, ArrayRef<Value*>(Idxs), "gep1");
    Gep1->setIsInBounds(true);
    
    GetElementPtrInst *Gep2 = GetElementPtrInst::Create(I32, Base, ArrayRef<Value*>(Idxs), "gep2");
    Gep2->setIsInBounds(false);
    
    Gep1->andIRFlags(Gep2);
    
    std::cout << "Gep1 inbounds: " << Gep1->isInBounds() << "\n";
    return 0;
}
