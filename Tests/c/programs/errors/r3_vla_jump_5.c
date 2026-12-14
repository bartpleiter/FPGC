// error: jump into the scope
int f(int n) { int r = 0; goto in; { typedef int T[n]; in: r = sizeof(T); } return r; }
int main(void) { return f(1) != 1; }
