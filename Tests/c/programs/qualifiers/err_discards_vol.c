// error: assignment discards qualifiers
int main(void) { volatile int a = 1; int *p; p = &a; return *p; }
