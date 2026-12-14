// error: jump into the scope
int main(void)
{
  int n = 3;
  switch (n) {
    int a[n];
    case 1: a[0] = 1;
  }
  return 0;
}
