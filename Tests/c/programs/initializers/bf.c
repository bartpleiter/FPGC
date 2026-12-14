int putchar(int c);

int prog[80] = {
    '+', '+', '+', '+', '+', '+', '+', '+', '[', '>', '+', '+', '+', '+', '+', '+',
    '+', '+', '+', '<', '-', ']', '>', '.', '+', '+', '+', '+', '+', '+', '+', '+',
    '+', '+', '+', '+', '+', '+', '+', '+', '+', '+', '+', '+', '+', '+', '+', '+',
    '+', '+', '+', '+', '+', '+', '+', '+', '+', '.', '>', '+', '+', '+', '+', '+',
    '+', '+', '+', '+', '+', '.',
};
int tape[30];

int main(void)
{
    int pc = 0;
    int *p = tape;
    int steps = 0;
    while (prog[pc]) {
        int op = prog[pc];
        if (op == '+')
            ++*p;
        else if (op == '-')
            --*p;
        else if (op == '>')
            p++;
        else if (op == '<')
            p--;
        else if (op == '.')
            putchar(*p);
        else if (op == '[' && *p == 0) {
            int depth = 1;
            while (depth) {
                pc++;
                depth += (prog[pc] == '[') - (prog[pc] == ']');
            }
        } else if (op == ']' && *p != 0) {
            int depth = 1;
            while (depth) {
                pc--;
                depth += (prog[pc] == ']') - (prog[pc] == '[');
            }
        }
        pc++;
        steps++;
    }
    return steps % 256;
}
