#include <stdio.h>
#include <limits.h>
int main(void) {
    int v[] = { 0, 1, -1, 42, -42, 255, 1000000, INT_MAX, INT_MIN };
    unsigned u[] = { 0, 1, 8, 255, 4096, 0x7fffffffu, 0x80000000u, UINT_MAX };
    int i;
    for (i = 0; i < 9; i++) printf("[%d] [%i] [%5d] [%-5d|] [%.3d] [%.0d] [%8.4d]\n", v[i], v[i], v[i], v[i], v[i], v[i], v[i]);
    for (i = 0; i < 8; i++) printf("[%u] [%o] [%x] [%X] [%.0u] [%.0x] [%6.3o] [%-10x|]\n", u[i], u[i], u[i], u[i], u[i], u[i], u[i], u[i]);
    printf("plain text, no conversions\n");
    printf("%d%d%d|%u%x\n", 1, 22, 333, 4u, 0xabcu);
    printf("[%%] [%5d%%]\n", 7);
    return 0;
}
