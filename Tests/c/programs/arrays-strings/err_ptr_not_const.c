// error: initializer is not constant
int y;
int *p = &y;
int *q = p;
int main(void) { return 0; }
