// error: negative width in bit-field 'x'
struct S { int x : -1; };
int main(void) { return 0; }
