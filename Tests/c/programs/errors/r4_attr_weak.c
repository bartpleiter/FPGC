// error: attribute 'weak' is not supported
int f(void) __attribute__((weak));
int f(void) { return 0; }
int main(void) { return f(); }
