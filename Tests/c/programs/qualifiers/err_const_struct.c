// error: assignment of read-only location
struct P { int x; }; int main(void) { const struct P p = { 1 }; p.x = 2; return p.x; }
