extern int tent;
extern int table[];
static int local_t;
void set_tent(int v) { tent = v + local_t; table[2] = 9; }
