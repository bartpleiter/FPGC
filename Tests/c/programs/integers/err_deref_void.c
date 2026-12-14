// error: dereferencing a 'void *'
int main(void) { int x; void *v; v = &x; return *v; }
