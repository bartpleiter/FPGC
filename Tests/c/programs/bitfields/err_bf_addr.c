// error: cannot take the address of a bit-field
struct S { int x : 3; };
int main(void) { struct S s; int *p = &s.x; return 0; }
