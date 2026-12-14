// error: incompatible type for an assignment
int g(char c) { return c; } int main(void) { int (*fp)(int); fp = g; return fp(1); }
