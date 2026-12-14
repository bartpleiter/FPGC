// error: not an lvalue
struct P { int x; };
struct P f(void) { struct P p; p.x = 1; return p; }
int main(void) { f().x = 2; return 0; }
