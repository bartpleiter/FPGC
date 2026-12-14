// error: 'struct S' used where a scalar is required
struct S { int x; };
int main(void) { struct S s; s.x = 1; return s + 1; }
