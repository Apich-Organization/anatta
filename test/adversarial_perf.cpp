#include <llvm/IR/Instructions.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/Support/raw_ostream.h>
#include <iostream>

using namespace llvm;

int main() {
    LLVMContext Ctx;
    Module M("test", Ctx);
    Function *F = Function::Create(FunctionType::get(Type::getVoidTy(Ctx), {PointerType::getUnqual(Ctx)}, false), GlobalValue::ExternalLinkage, "f", &M);
    BasicBlock *BB = BasicBlock::Create(Ctx, "entry", F);
    IRBuilder<> Builder(BB);
    
    Type *I32 = Type::getInt32Ty(Ctx);
    Value *Ptr = F->getArg(0);
    
    // Create 5000 unnamed loads and adds.
    for (int i = 0; i < 5000; ++i) {
        // No name given -> hasName() is false!
        Value *L = Builder.CreateLoad(I32, Ptr); 
        Builder.CreateAdd(L, ConstantInt::get(I32, 1));
    }
    
    Builder.CreateRetVoid();
    
    std::error_code EC;
    raw_fd_ostream OS("test/adversarial_perf_unnamed.ll", EC);
    M.print(OS, nullptr);
    return 0;
}
