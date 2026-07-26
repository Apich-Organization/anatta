#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

// 1. Monadic Memory Load/Store Elimination
// Tests that local variable allocation, store, and load operations are completely erased
// by the monadic reduction rule: Read(Write(M, P, V), P) => V
int test_monadic_memory_elimination(int input_val) {
    int local_box = input_val * 42; // Imperative assignment (Store to stack alloca)
    int read_back = local_box;      // Imperative read (Load from stack alloca)
    return read_back + 10;          // Should reduce to pure arithmetic: (input_val * 42) + 10
}

// 2. Monadic Pointer Arithmetic (+Offset) Reduction
int test_monadic_pointer_offset(int *array, int idx) {
    array[idx] = 100;
    int val = array[idx]; // Matching pointer store/load forwarding
    return val + 5;
}

int main() {
    printf("[MONADIC MEMORY TEST 1] Testing alloca/store/load elimination...\n");
    int res1 = test_monadic_memory_elimination(5);
    printf("  test_monadic_memory_elimination(5) = %d (Expected: 220)\n", res1);
    if (res1 != 220) return 1;

    printf("[MONADIC MEMORY TEST 2] Testing pointer offset store/load forwarding...\n");
    int buf[10];
    int res2 = test_monadic_pointer_offset(buf, 3);
    printf("  test_monadic_pointer_offset(buf, 3) = %d (Expected: 105)\n", res2);
    if (res2 != 105) return 1;

    printf("====================================================\n");
    printf("[MONADIC MEMORY SUITE SUCCESS] All Monadic Memory tests passed!\n");
    printf("====================================================\n");
    return 0;
}
