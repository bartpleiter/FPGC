/* an assignment to a double converts an integer first (C99 6.5.16.2) */
int main(void) {
    double d;
    d = 23;
    if (d != 23) return 1;
    double e = 0;
    e = 1;
    if (e != 1.0) return 2;
    return 0;
}
