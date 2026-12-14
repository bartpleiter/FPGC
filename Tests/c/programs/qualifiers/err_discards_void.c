// error: assignment discards qualifiers
int main(void) { int a = 1; const void *cv = &a; int *p = cv; return *p; }
