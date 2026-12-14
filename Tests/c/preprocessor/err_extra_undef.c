// error: extra tokens at end of #undef directive
#define X
#undef X junk
int x;
