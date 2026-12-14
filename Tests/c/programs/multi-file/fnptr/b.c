typedef int (*op_t)(int, int);
static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static int mul(int a, int b) { return a * b; }
op_t ops[3] = { add, sub, mul };
op_t pick(int i) { return ops[i]; }
