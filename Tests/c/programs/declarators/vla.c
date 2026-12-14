/* Variable-length arrays, C99 6.7.5.2: the size is evaluated when the
   declaration is reached, sizeof of a VLA is computed at run time (6.5.3.4p2), the storage
   ends with the block (6.2.4p6), so a loop doesn't grow the stack. */
/* No headers; set() stands in for memset. */
static void set(char *p, int v, unsigned n) {
  while (n--) *p++ = (char)v;
}

static int sum(int n, const int a[n]) {
  int s = 0;
  for (int i = 0; i < n; i++) s += a[i];
  return s;
}

static void fill(int n, int m, int a[n][m]) {
  for (int i = 0; i < n; i++)
    for (int j = 0; j < m; j++) a[i][j] = i * 100 + j;
}

static int many(int a, int b, int c, int d, int e, int f, int g, int h) {
  return a + b + c + d + e + f + g + h;
}

static int depth(int n) {
  char buf[n + 1];
  set(buf, n, sizeof buf);
  if (n == 0) return buf[0];
  int r = depth(n - 1);
  return r + buf[n];
}

static int loop(int rounds, int n) {
  int total = 0;
  for (int k = 0; k < rounds; k++) {
    int v[n];
    for (int i = 0; i < n; i++) v[i] = k + i;
    total += v[n - 1] - v[0];
    if (k % 7 == 3) continue;
  }
  return total;
}

int main(void) {
  int r = 0;
  volatile int n = 5, m = 3;

  int a[n];
  for (int i = 0; i < n; i++) a[i] = i + 1;
  if (sizeof a != 5 * sizeof(int)) r |= 1;
  if (sum(n, a) != 15) r |= 2;

  int b[n][m];
  fill(n, m, b);
  if (sizeof b[0] != 3 * sizeof(int) || sizeof b != 15 * sizeof(int)) r |= 4;
  int (*p)[m] = b;
  if (p[4][2] != 402 || *(*(p + 2) + 1) != 201) r |= 8;

  int k = n;
  typedef int T[k];
  k = 100;
  if (sizeof(T) != 5 * sizeof(int)) r |= 16;

  int s = 2;
  if (sizeof(int[s++]) != 2 * sizeof(int) || s != 3) r |= 32;

  char c[n];
  double d[m];
  set(c, 'x', sizeof c);
  for (int i = 0; i < m; i++) d[i] = i * 0.5;
  if (c[4] != 'x' || d[2] != 1.0) r |= 64;
  if (many(a[0], a[1], a[2], a[3], a[4], b[1][1], (int)d[2], c[0]) != 15 + 101 + 1 + 'x') r |= 128;

  if (depth(20) != 20 * 21 / 2) r |= 256;
  if (loop(100000, 100) != 100000 * 99) r |= 512;
  return r;
}
