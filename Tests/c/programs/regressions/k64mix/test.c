/* a 64-bit argument next to a narrow one, prototyped and K&R */
unsigned long long g(void);
unsigned long long pt(unsigned long long a, unsigned long long b);
unsigned long long pt(unsigned long long a, unsigned long long b) { return a + b; }
unsigned long long pr(a, b)
    unsigned long long a;
    unsigned long long b;
{ return a + b; }
int main(void)
{
    unsigned long long x = g();
    unsigned long long y = pt(x, 9);
    unsigned long long z = pr(x, 9);
    return y == x + 9 && z == x + 9 ? 0 : 1;
}
unsigned long long g(void) { return 7; }