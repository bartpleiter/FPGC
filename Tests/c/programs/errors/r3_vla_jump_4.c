// error: jump into the scope
int f(int n) { int r = 0; switch (n) { case 1: { int a[n]; case 2: r = 1; a[0] = r; } } return r; }
int main(void) { return f(1) != 1; }
