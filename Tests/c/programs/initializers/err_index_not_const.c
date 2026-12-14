// error: array index in an initializer is not constant
int main(void) { int n = 1; int a[3] = {[n] = 1}; return a[0]; }
