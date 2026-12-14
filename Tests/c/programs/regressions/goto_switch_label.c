#include <stdio.h>
int main(void) {
    int x = 3;
    goto L;
    switch (x) {
    L: printf("L\n");
    case 2: printf("two\n"); break;
    default: printf("def\n");
    }
    printf("end\n");
    return 0;
}
