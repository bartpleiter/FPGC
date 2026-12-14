#include <stdio.h>
int main(void) {
    long long n = 5;
    int vla[n];
    int i;
    for (i = 0; i < 5; i++) vla[i] = i * i;
    printf("%d %d\n", (int)sizeof vla, vla[4]);
    return 0;
}
