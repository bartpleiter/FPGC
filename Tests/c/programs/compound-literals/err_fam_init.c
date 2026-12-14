// error: initialization of a flexible array member
struct S { int n; int a[]; }; struct S s = { 1, { 2, 3 } }; int main(void) { return s.n; }
