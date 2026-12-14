// error: invalid operand
int main(void)
{
  int *p = 0;
  int x = (int)-p;   /* 6.5.3.3p2: unary - needs an arithmetic operand */
  return x;
}
