// error: no member named 'z' in 'struct S'
struct S { int x; };
int main(void) { struct S s; return s.z; }
