// error: incomplete
struct Inc;
extern struct Inc arr_in[2];
int f(void) { struct Inc *p = arr_in; return p != 0; }
int main(void) { return f(); }
