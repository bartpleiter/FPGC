// error: zero width for bit-field 'x'
struct S { int x : 0; };
int main(void) { return 0; }
