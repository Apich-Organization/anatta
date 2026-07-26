#include <stdio.h>
#include <stdlib.h>

void test_load_cse(int* p, int* q) {
    // First load
    int a = *p;
    
    // Store to q, which may alias with p
    *q = 30;
    
    // Second load
    int b = *p;
    
    printf("a = %d, b = %d\n", a, b);
}

int main() {
    int x = 10;
    test_load_cse(&x, &x);
    return 0;
}
