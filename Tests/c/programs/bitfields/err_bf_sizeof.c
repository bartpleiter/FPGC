// error: sizeof of a bit-field
struct S { int x : 3; };
int main(void) { struct S s; return sizeof s.x; }
