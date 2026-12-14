// error: type 'char' is promoted when passed through '...'
int f(int n, ...) { __builtin_va_list ap; int c; __builtin_va_start(ap, n); c = __builtin_va_arg(ap, char); __builtin_va_end(ap); return c; } int main(void) { return f(1, 65); }
