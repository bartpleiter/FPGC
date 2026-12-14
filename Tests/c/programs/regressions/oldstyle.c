/* K&R definitions (C99 6.9.1). */
int add(a, b)
    int a;
    int b;
{
    return a + b;
}
static int inc(x)
    int x;
{ return x + 1; }
int take_ptr(p) char *p; { return *p - '0'; }
int main(void) {
    int ok = add(2, 3) == 5;
    ok = ok && inc(41) == 42;
    ok = ok && take_ptr("7") == 7;
    return ok ? 0 : 1;
}
