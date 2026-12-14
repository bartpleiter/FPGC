// error: assignment discards qualifiers
int get(int *p) { return *p; } int main(void) { const int a = 1; return get(&a); }
