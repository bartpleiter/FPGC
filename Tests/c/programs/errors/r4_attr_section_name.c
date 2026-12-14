// error: attribute 'section' is not supported
int g __attribute__((__section__(".fast"))) = 1;
int main(void) { return g - 1; }
