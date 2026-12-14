// error: 'struct S' used where a scalar is required
struct S { int x; };
int main(void) { struct S a, b; a.x = b.x = 1; return a == b; }
