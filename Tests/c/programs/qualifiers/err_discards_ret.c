// error: assignment discards qualifiers
const int *f(void); int *g(void) { return f(); } int main(void) { return 0; }
