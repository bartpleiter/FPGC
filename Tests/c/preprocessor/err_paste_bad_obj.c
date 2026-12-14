// error: pasting "x" and "+" does not give a valid preprocessing token
#define P x ## +
int P;
