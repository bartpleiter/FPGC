// error: empty initializer
struct a { int x; }; int main(void) { struct a s = {}; return s.x; }
