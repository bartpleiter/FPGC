// error: enumerator value is not
/* Constraint: an enumeration constant needs an integer constant expression (C99 6.6p6). */
enum { E = 1.0 };
int main(void)
{
    return E;
}
