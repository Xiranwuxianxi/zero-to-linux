/* 第 4 课练习 */

/* 把 v 的第 n 位（从 0 数）变成 1，其余不变 */
u64 set_bit(u64 v, int n)
{
    TODO();
}

/* 把 v 的第 n 位变成 0，其余不变 */
u64 clear_bit(u64 v, int n)
{
    TODO();
}

/* 把 x 向上凑成 a 的整数倍。a 一定是 2 的幂。例：align_up(5000, 4096) = 8192 */
u64 align_up(u64 x, u64 a)
{
    TODO();
}

struct list_head { struct list_head *next, *prev; };

struct task {
    int pid;
    struct list_head node;      /* 链表节点嵌在中间 */
    int prio;
};

/* 把 n 插到 head 前面，也就是整条链的末尾 */
void list_add_tail(struct list_head *n, struct list_head *head)
{
    TODO();
}

/* node 指向某个 task 里的 node 成员，返回这个 task 的地址 */
struct task *task_of(struct list_head *node)
{
    TODO();
}

/* 把整条链上所有 task 的 pid 加起来 */
int sum_pids(struct list_head *head)
{
    TODO();
}

/* 一组函数指针。调用 ops 里的 read；如果它是空指针，返回 -22 */
struct ops { int (*read)(int); };
int call_read(const struct ops *ops, int arg)
{
    TODO();
}
