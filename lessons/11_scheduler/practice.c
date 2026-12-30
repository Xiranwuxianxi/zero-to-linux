/* 第 11 课练习 */

struct task {
    int pid;
    bool runnable;      /* 能不能运行（没在睡觉） */
    u64 weight;         /* 普通 = 1024 */
    u64 vruntime;
};

/* 跑了一个时钟周期之后，更新 vruntime：普通权重增加 1024，权重翻倍则只增加一半 */
void charge(struct task *t)
{
    TODO();
}

/* 在能运行的进程里，挑 vruntime 最小的；一个都没有就返回 NULL */
struct task *pick_next(struct task *t, int n)
{
    TODO();
}

/* 模拟 ticks 个时钟周期：每个周期挑一个来跑，然后记账。返回 pid 一共跑了几个周期 */
int simulate(struct task *t, int n, int ticks, int pid)
{
    TODO();
}
