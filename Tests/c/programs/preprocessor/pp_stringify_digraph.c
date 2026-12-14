#include <stdio.h>
#define XS(...) XS2(__VA_ARGS__)
#define XS2(...) #__VA_ARGS__
#define D <: :> <% %>
int main(void)
{
printf("%s\n", XS(D));
return 0;
}
