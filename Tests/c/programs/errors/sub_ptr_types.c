// error: subtracting pointers of different types
int main(void) { int x; int *p; int **q; p = &x; q = &p; return p - q; }
