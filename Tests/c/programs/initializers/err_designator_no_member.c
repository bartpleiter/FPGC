// error: no member named 'z' in 'struct P'
struct P { int x, y; };
struct P p = {.z = 1};
int main(void) { return 0; }
