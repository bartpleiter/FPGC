// error: bit-field 'p' has an invalid type
struct S { int *p : 3; };
int main(void) { return 0; }
