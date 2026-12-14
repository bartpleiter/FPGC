#include "sq.h"
int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int use_b(int x);
int main(void) { pr(sq(7)); pr(cube(3)); pr(use_b(5)); return sq(2); }
