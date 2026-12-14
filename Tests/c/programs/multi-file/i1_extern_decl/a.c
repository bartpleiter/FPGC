#include <stdio.h>
inline int sq(int x) { return x * x; }
extern int sq(int);
int use_sq(int);
int main(void) { printf("%d %d\n", sq(5), use_sq(6)); return 0; }
