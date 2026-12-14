// error: adding two pointers
int main(void) { int x; int *p; int *q; p = &x; q = &x; p + q; return 0; }
