// error: multiple definition of C_f
int f(void) { return 1; }
int main(void) { return f(); }
