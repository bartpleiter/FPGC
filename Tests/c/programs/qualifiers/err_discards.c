// error: assignment discards qualifiers
int main(void) { int a = 1; const int *cp = &a; int *p = cp; return *p; }
