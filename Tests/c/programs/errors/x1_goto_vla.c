// error: jump into the scope
/* 6.8.6.1p1: a goto may not jump into the scope of an identifier with a variably modified type */
int main(void) {
  int n = 3;
  goto in;
  {
    int a[n];
  in:
    a[0] = 1;
  }
  return 0;
}
