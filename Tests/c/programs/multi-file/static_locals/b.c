static int next_a(void) { static int n = 50; return n += 2; }
int next_b(void) { static int n; n++; return n * 100 + next_a(); }
