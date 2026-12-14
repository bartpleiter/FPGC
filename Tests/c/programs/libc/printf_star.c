#include <stdio.h>
int main(void) {
    int w, p;
    for (w = -6; w <= 6; w += 3) printf("[%*d] [%-*d|] [%*s|]\n", w, 42, w, 42, w, "ab");
    for (p = -2; p <= 4; p++) printf("[%.*d] [%.*s] [%.*x]\n", p, 7, p, "abcdef", p, 0u);
    printf("[%*.*d] [%-*.*d|] [%0*d] [%*c]\n", 8, 4, -12, 8, 4, -12, 6, -3, 4, 'z');
    printf("[%.d] [%.s] [%5.d] [%.u]\n", 0, "abc", 0, 5u);
    return 0;
}
