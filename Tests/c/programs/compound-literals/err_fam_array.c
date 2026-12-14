// error: invalid use of a struct with a flexible array member
struct S { int n; int a[]; }; struct S arr[2]; int main(void) { return 0; }
