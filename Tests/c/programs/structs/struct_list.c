int putchar(int c);
void pr(int v) { unsigned u = v < 0 ? -(unsigned)v : (unsigned)v; char b[12]; int n = 0; if (v < 0) putchar(45); do { b[n++] = 48 + u % 10; u /= 10; } while (u); while (n) putchar(b[--n]); putchar(10); }
struct Node { int val; struct Node *next; };
struct Node pool[10];
struct Node *head;
void push(int v, int k) { pool[k].val = v; pool[k].next = head; head = &pool[k]; }
int sum(struct Node *n) { int s = 0; while (n) { s += n->val; n = n->next; } return s; }
int main(void) {
    int i;
    struct Node *n;
    for (i = 0; i < 10; i++) push(i * i, i);
    pr(sum(head));
    for (n = head; n; n = n->next) if (n->val % 2) n->val = 0;
    pr(sum(head));
    pr(head->next->next->val);
    pr(pool[3].next == &pool[2]);
    pr(pool[0].next == 0);
    return head->val;
}
