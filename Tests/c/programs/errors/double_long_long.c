// error: invalid combination of type specifiers
/* 6.7.2p2: double long long is not a valid list. */
int main(void) {
    double long long x = 0;
    return (int)x;
}
