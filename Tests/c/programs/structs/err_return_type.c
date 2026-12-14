// error: incompatible type for a return
struct P { int x; };
struct P f(int x) { return x; }
int main(void) { return f(1).x; }
