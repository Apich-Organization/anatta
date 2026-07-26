#!/usr/bin/env python3
import os
import sys
import subprocess
import time

def run_command(cmd, cwd=None):
    print(f"[RUN] {cmd}")
    res = subprocess.run(cmd, shell=True, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if res.returncode != 0:
        print(f"[ERROR] Command failed with exit code {res.returncode}:")
        print(res.stdout)
        print(res.stderr)
        sys.exit(1)
    return res.stdout

def main():
    root_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    pass_so = os.path.join(root_dir, "build", "AnattaAlgebraicPass.so")
    
    if not os.path.exists(pass_so):
        print(f"[BUILD] Building LLVM Pass shared object...")
        run_command("cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build", cwd=root_dir)

    print("\n====================================================")
    print("      ANATTA PASS AUTOMATED VERIFICATION HARNESS")
    print("====================================================\n")

    # 1. Compile C Unsafe Suite
    c_src = os.path.join(root_dir, "test", "c_unsafe_suite.c")
    c_ll = os.path.join(root_dir, "test", "c_unsafe.ll")
    c_opt_ll = os.path.join(root_dir, "test", "c_unsafe_opt.ll")
    c_bin = os.path.join(root_dir, "test", "c_unsafe_bin")

    print("[STEP 1] Compiling C Unsafe Suite to LLVM IR...")
    run_command(f"clang -O2 -S -emit-llvm -std=gnu17 {c_src} -o {c_ll}")

    print("[STEP 2] Executing Anatta Algebraic Reduction Pass on C IR...")
    run_command(f"opt -load-pass-plugin={pass_so} -passes=algebraic-reduction -S {c_ll} -o {c_opt_ll}")

    print("[STEP 3] Compiling transformed C IR to executable binary...")
    run_command(f"clang -O2 {c_opt_ll} -o {c_bin}")

    print("[STEP 4] Executing transformed C Unsafe Binary...")
    c_output = run_command(c_bin)
    print(c_output)

    # 2. Compile C++23 Unsafe Suite
    cxx_src = os.path.join(root_dir, "test", "cxx_unsafe_suite.cpp")
    cxx_ll = os.path.join(root_dir, "test", "cxx_unsafe.ll")
    cxx_opt_ll = os.path.join(root_dir, "test", "cxx_unsafe_opt.ll")
    cxx_bin = os.path.join(root_dir, "test", "cxx_unsafe_bin")

    print("[STEP 5] Compiling C++23 Unsafe Suite to LLVM IR...")
    run_command(f"clang++ -O2 -std=c++23 -S -emit-llvm {cxx_src} -o {cxx_ll}")

    print("[STEP 6] Executing Anatta Algebraic Reduction Pass on C++23 IR...")
    run_command(f"opt -load-pass-plugin={pass_so} -passes=algebraic-reduction -S {cxx_ll} -o {cxx_opt_ll}")

    print("[STEP 7] Compiling transformed C++23 IR to executable binary...")
    run_command(f"clang++ -O2 {cxx_opt_ll} -o {cxx_bin}")

    print("[STEP 8] Executing transformed C++23 Unsafe Binary...")
    cxx_output = run_command(cxx_bin)
    print(cxx_output)

    print("\n====================================================")
    print(" [ALL TESTS PASSED] Pass transformation & runtime verification complete!")
    print("====================================================\n")

if __name__ == "__main__":
    main()
