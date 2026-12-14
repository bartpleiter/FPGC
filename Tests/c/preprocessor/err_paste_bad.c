// error: pasting "+" and "-" does not give a valid preprocessing token
#define F(a, b) a ## b
int x = 1 F(+, -) 2;
