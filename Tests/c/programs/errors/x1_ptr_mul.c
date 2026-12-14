// error: invalid operand
int main(void)
{
  int *p = 0;
  int x = (int)(p * 2);   /* 6.5.5p2: * needs arithmetic operands */
  return x;
}
