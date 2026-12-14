/* 6.8.4.2p3, 6.6p6: case labels are integer constant expressions, converted to the promoted type */
#include <stdio.h>
#define K (sizeof(int) * 2)
int f(int v) {
    switch (v) {
    case (char)300: return 1;
    case K: return 2;
    case 'a' - 'b' + 10: return 3;
    case (int)3.9: return 4;
    case -(unsigned)1 >> 31: return 5;
    }
    return 0;
}
int main(void) {
    printf("%d %d %d %d %d %d\n", f(44), f(8), f(9), f(3), f(1), f(0));
    return 0;
}
