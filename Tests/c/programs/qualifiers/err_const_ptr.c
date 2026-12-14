// error: assignment of read-only location
int main(void) { int a = 1; int *const p = &a; p = 0; return a; }
