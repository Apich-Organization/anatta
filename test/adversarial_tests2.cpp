#include <iostream>
#include <atomic>
#include <cmath>

extern "C" void atomic_barrier();
extern "C" int dummy();

// Test 1: Atomic Wormhole Violation (CSE across barriers)
extern "C" int test_atomic_wormhole(int a, int b) {
    int x = a + b;
    atomic_barrier();
    int y = a + b;
    return x + y; // Should NOT be optimized to x + x if barrier is respected
}

// Test 2: Select Instruction Type/Predicate confusion
extern "C" int test_select_confusion(bool cond, int a, int b, long c, long d) {
    int sel1 = cond ? a : b;
    long sel2 = cond ? c : d;
    return sel1 + (int)sel2; // Pure operations, should be safely handled
}

// Test 3: FP flags
extern "C" float test_fp_flags(float a, float b) {
    // If one is fast and the other is strict, merging should drop fast.
    float x = a * b; // strict
    float y = a * b; // strict
    return x + y;
}

// Test 4: PHI node cycles
extern "C" int test_phi_cycle(int n) {
    int a = 0;
    for (int i = 0; i < n; i++) {
        a = a + i;
        if (a > 100) break;
    }
    return a;
}

// Test 5: Vector math (simulated via IR normally, in C++ via extensions)
typedef int v4i32 __attribute__((vector_size(16)));
extern "C" v4i32 test_vector_math(v4i32 a, v4i32 b) {
    v4i32 x = a + b;
    v4i32 y = a + b;
    return x + y;
}
