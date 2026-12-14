#include "common.h"
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
int table[4] = { 10, 20, 30, 41 };
void acc_add(struct Acc *a, int v) { a->sum += v; a->n++; counter++; }
int acc_mean(struct Acc a) { return a.n ? a.sum / a.n : 0; }
const char *greeting(void) { return "hello from b"; }
