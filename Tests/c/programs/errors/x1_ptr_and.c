// error: invalid operand
int main(void)
{
  int *p = 0;
  int x = (int)(p & 1);    /* 6.5.10p2: & needs integer operands */
  return x;
}
