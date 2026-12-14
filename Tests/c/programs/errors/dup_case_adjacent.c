// error: duplicate case value
/* 6.8.4.2p3: the second label is the statement of the first. */
int main(void) {
    switch (1) {
    case 1: case 1: return 1;
    }
    return 0;
}
