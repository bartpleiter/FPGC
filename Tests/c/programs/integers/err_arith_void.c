// error: arithmetic on a 'void *'
int main(void) { int x; void *v; v = &x; v = v + 1; return 0; }
