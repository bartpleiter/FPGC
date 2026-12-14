// error: incompatible type
int main(void) { int x; int *p; p = &x; int y = p; return y; }
