// error: redefinition of 'struct S'
struct S { int a; };
struct S { int b; };
int main(void) { return 0; }
