/* Old-style (K&R) definitions, C99 6.9.1: the declaration list gives the parameters' types,
   a call applies the default argument promotions, a float parameter converts on entry. */
int f(a) int a; { return a + 1; }
double half(x) float x; { return x / 2; }
int sum(c, s, n) char c; short s; long n; { return c + s + (int)n; }
int mul();
int mul(a, b) int a, b; { return a * b; }
int main(void) {
  int r = 0;
  if (f(1) != 2) r |= 1;
  if (half(3.0f) != 1.5) r |= 2;
  if (sum('a', 2, 3L) != 'a' + 5) r |= 4;
  if (mul(6, 7) != 42) r |= 8;
  return r;
}
