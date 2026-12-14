// error: attribute 'packed' is not supported
struct P { char c; int i; } __attribute__((__packed__));
int main(void) { return sizeof(struct P) == 5; }
