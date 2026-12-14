// error: attribute 'packed' is not supported
struct P { short a; short b; } __attribute__((__packed__));
struct O { struct P p; char c; };
int main(void) { return sizeof(struct O) == 5; }
