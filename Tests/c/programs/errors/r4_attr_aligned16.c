// error: alignment above 4 is not supported
static int g __attribute__((aligned(16)));
int main(void) { return g; }
