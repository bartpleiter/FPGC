// error: initializer is not constant
struct P { int x, y; };
struct P a;
struct P b = a;
int main(void) { return 0; }
