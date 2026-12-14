// error: assignment of read-only location
int main(void) { int a = 1; const int *p = &a; (*p)++; return a; }
