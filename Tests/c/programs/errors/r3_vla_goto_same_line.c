// error: jump into the scope
int f(int n) { int r = 0; goto L; int a[n]; L: r = 1; return r; }
int main(void) { return f(3) - 1; }
