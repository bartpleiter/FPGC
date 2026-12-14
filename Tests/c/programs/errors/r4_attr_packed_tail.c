// error: attribute 'packed' is not supported
struct Q { short s; char c; } __attribute__((packed));
int main(void) { return sizeof(struct Q) == 3; }
