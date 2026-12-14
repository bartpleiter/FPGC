#include <stdio.h>
struct mx { char c; float f; };
static double k2(struct mx m) { return m.c; }
static double k4(struct mx m, long long ll) { return m.c + 1.0; }
int main(void) {
    struct mx m1 = { 1, 0.5f };
    printf("%g\n", k2(m1));
    printf("%g\n", k4(m1, 5));
    return 0;
}
