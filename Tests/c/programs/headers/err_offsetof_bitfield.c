// error: cannot apply 'offsetof' to a bit-field
#include <stddef.h>
struct S { int a; unsigned b : 3; };
int main(void) { return offsetof(struct S, b); }
