// error: flexible array member in union
union U { int n; int a[]; }; int main(void) { return 0; }
