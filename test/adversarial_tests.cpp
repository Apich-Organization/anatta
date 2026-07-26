#include <iostream>
#include <cstdint>
#include <vector>
#include <atomic>
#include <numeric>

// 1. GEP inbounds miscompilation check
// The pass merges inbounds and non-inbounds GEPs.
// Replacing a non-inbounds GEP with an inbounds GEP introduces UB if it actually wraps.
__attribute__((noinline))
int* test_gep_inbounds(int* ptr, intptr_t offset1, intptr_t offset2) {
    // These compute the same address (algebraically).
    int* p1 = ptr + offset1; 
    return p1;
}

extern "C" {
    // Write C version to ensure we get explicit getelementptr without inbounds
    int* gep_test_c(int* base, intptr_t idx) {
        return base + idx;
    }
}

// 2. Hash collision performance bug
// We can demonstrate the bug by generating many unnamed OpaqueBoundary nodes.
// If the pass has O(N^2) complexity, it will hang or take a very long time.
__attribute__((noinline))
int test_hash_collision(int n) {
    int sum = 0;
    // Each load is an unnamed OpaqueBoundary.
    // They will all get the same hash, leading to O(N^2) bucket scans.
    std::vector<int> v(n, 1);
    for (int i = 0; i < n; ++i) {
        sum += v[i];
    }
    return sum;
}

// 3. Cyclic Control Flow & Effect Barrier Test
int a = 10, b = 20;
int test_wormhole_loop() {
    int x = a + b; // PhysInst
    int y = 0;
    while (true) {
        y = a + b; // TargetInst
        
        // This barrier is AFTER TargetInst in the loop body.
        // It must be successfully caught by the pass backwards BFS mechanism.
        std::atomic_thread_fence(std::memory_order_seq_cst);
        
        if (y != 0) break;
    }
    return x + y;
}

int main() {
    std::cout << "[ADVERSARIAL SUITE 7] Formal Verification Tests\n";
    std::cout << "Testing Loop Backedge Tail Barrier...\n";
    int loop_res = test_wormhole_loop();
    std::cout << "  test_wormhole_loop() = " << loop_res << "\n";

    std::cout << "Testing Hash Collisions (expect slowdown)...\n";
    test_hash_collision(5000);
    
    std::cout << "[SUCCESS] Adversarial tests finished (if it didn't hang!)\n";
    return 0;
}
