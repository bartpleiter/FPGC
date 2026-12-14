#include <stdio.h>
inline int sq(int x) { return x * x; }
int sq(int);
int use_sq(int v);
int main(void) { printf("%d\n", use_sq(3)); return 0; }
