// error: conflicting types for 'f'
int f(); int f(char c) { return c; } int main(void) { return f(1); }
