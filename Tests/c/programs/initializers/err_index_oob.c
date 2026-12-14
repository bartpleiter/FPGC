// error: array index out of bounds in an initializer
int a[3] = {[3] = 1};
int main(void) { return 0; }
