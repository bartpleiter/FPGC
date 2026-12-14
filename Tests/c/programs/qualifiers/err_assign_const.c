// error: assignment of read-only location
int main(void) { const int x = 1; x = 2; return x; }
