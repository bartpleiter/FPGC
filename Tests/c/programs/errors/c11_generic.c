// error: '_Generic' is not supported
int main(void) { int x = 0; return _Generic(x, int: 1, default: 0); }
