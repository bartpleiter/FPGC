/* Floating constants in a program with no `float` or `double` keyword:
 * a one-call build must still bring in the soft-double runtime. gcc: exit status 3. */
int main(void) {
    int x = 3;
    return (int)(x * 2.5) - 7 + (x < 3.5) + (int)(1.5 + 0.25 * x);
}
