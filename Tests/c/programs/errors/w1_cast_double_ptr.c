// error: invalid cast
/* Constraint: a cast to a pointer type needs an integer or pointer operand (C99 6.5.4). */
int main(void)
{
    char *p = (char *)1.0;
    return p != 0;
}
