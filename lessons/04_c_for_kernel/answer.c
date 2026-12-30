#include <stddef.h>

u64 set_bit(u64 v, int n)     { return v | (1UL << n); }
u64 clear_bit(u64 v, int n)   { return v & ~(1UL << n); }
u64 align_up(u64 x, u64 a)    { return (x + a - 1) & ~(a - 1); }

struct list_head { struct list_head *next, *prev; };

struct task {
    int pid;
    struct list_head node;
    int prio;
};

void list_add_tail(struct list_head *n, struct list_head *head)
{
    n->prev = head->prev;
    n->next = head;
    head->prev->next = n;
    head->prev = n;
}

struct task *task_of(struct list_head *node)
{
    return (struct task *)((char *)node - offsetof(struct task, node));
}

int sum_pids(struct list_head *head)
{
    int sum = 0;

    for (struct list_head *p = head->next; p != head; p = p->next)
        sum += task_of(p)->pid;
    return sum;
}

struct ops { int (*read)(int); };
int call_read(const struct ops *ops, int arg)
{
    return ops->read ? ops->read(arg) : -22;
}
