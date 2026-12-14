// error: address of register variable 'a' requested
int main(void) { register int a[2]; a[0] = 1; return 0; }
