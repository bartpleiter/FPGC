/* an initializer list converts each element to the array's type (C99 6.7.9) */
int main(void) {
    double t[2] = { 0, 23 };
    double *p = t + 1;
    if (*p != 23.0) return 1;
    if (t[0] != 0) return 2;
    return 0;
}
