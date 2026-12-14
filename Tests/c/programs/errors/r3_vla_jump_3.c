// error: jump into the scope
int f(int n) { int r = 0; if (n) goto in; while (r < 1) { int a[n]; in: r++; a[0] = r; } return r; }
int main(void) { return f(1) != 1; }
