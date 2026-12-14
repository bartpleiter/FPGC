// error: invalid operand
/* Constraint: the ~ operator needs an integer operand (C99 6.5.3.3). */
int main(void)
{
    double d = 3;
    return (int)~d;
}
