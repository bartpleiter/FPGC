// error: array index in a non-array initializer
struct P { int x, y; };
struct P p = {[0] = 1};
int main(void) { return 0; }
