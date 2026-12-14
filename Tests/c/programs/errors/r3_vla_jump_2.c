// error: jump into the scope
int f(int n) { int r = 0; goto in; { int a[n]; { { in: r = 1; } } a[0] = r; } return r; }
int main(void) { return f(1) != 1; }
