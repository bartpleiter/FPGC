// error: attribute 'packed' is not supported
struct P { char c; int i; } __attribute__((packed));
int main(void) { return sizeof(struct P) == 5; }
