/* gcc torture 20000808-1: an empty-parameter function defined BEFORE a K&R
 * function whose declaration list follows must not steal the list: the
 * interned 'void()' type was mutated in place, so bar()'s entry emitted a
 * parameter save that read uninitialized registers. Returns 11 on a bad
 * parameter, 12 when f never saw the right values. */
typedef struct { long p_x, p_y; } Point;
int checks;
void bar() { }
void f (p0, p1)
     Point p0, p1;
{
    if (p0.p_x != 1 || p1.p_y != 2)
        checks = 11;
    else
        checks = 1;
}
int main()
{
    Point p;
    p.p_x = 1;
    p.p_y = 2;
    bar();
    f(p, p);
    return checks == 1 ? 0 : (checks ? checks : 12);
}
