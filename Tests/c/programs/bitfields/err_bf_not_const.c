// error: bit-field width is not constant
int n = 3;
struct S { int x : n; };
int main(void) { return 0; }
