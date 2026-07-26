#include <stdio.h>
#include <stdint.h>

// 1. Type Mismatch Store-to-Load Forwarding Bug
// A stale value is forwarded because the intervening store has a different type.
__attribute__((noinline)) void test_type_mismatch() {
    float f = 2.0f;
    int i = 1;
    void *p = &f;
    
    // Store older value
    *(int*)p = 100;
    
    // Store newer value with different type (float)
    *(float*)p = 3.14f;
    
    // Load as int - should read the bit-pattern of 3.14f, NOT 100
    int loaded = *(int*)p;
    
    printf("Type mismatch test loaded: %d (expected %d)\n", loaded, *(int*)&f);
}

// 2. Load CSE ignores normal stores
// The second load is completely optimized away and replaced with the first load,
// ignoring the store that overwrote the value.
__attribute__((noinline)) void test_load_cse(int* p, int* q) {
    int first_load = *p;
    
    // Write through an aliasing pointer
    *q = 42;
    
    int second_load = *p;
    
    printf("Load CSE test: first = %d, second = %d (expected second = 42)\n", first_load, second_load);
}

int main() {
    test_type_mismatch();
    
    int val = 10;
    test_load_cse(&val, &val);
    
    return 0;
}
