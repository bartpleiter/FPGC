// error: too many initializers for 'struct P'
struct P { int x, y; };
struct P p = {1, 2, 3};
int main(void) { return 0; }
