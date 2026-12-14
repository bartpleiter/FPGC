// error: member 'self' has incomplete type
struct S { int a; struct S self; };
int main(void) { return 0; }
