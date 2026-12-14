// error: incompatible type for an argument
struct P { int x; };
struct Q { int x; };
int f(struct P p) { return p.x; }
int main(void) { struct Q q; q.x = 1; return f(q); }
