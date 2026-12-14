// error: duplicate case value
int main(void) {
    int i = 3;
    switch (i) {
    case 3: return 1;
    case 0x100000003LL: return 2;
    }
    return 0;
}
