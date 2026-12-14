// error: enumerator value is not constant
int main(void) { int x = 1; enum { A = x }; return A; }
