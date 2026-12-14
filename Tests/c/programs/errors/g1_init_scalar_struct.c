// error: invalid initializer
struct a { int x; }; int main(void) { struct a s = 1.5; return 0; }
