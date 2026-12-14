// error: invalid use of a struct with a flexible array member
struct S { int n; int a[]; }; struct T { int k; struct S s; }; int main(void) { return 0; }
