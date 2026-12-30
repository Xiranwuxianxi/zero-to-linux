struct task {
    int pid;
    bool runnable;
    u64 weight;
    u64 vruntime;
};

void charge(struct task *t)
{
    t->vruntime += 1024 * 1024 / t->weight;
}

struct task *pick_next(struct task *t, int n)
{
    struct task *best = NULL;

    for (int i = 0; i < n; i++)
        if (t[i].runnable && (!best || t[i].vruntime < best->vruntime))
            best = &t[i];
    return best;
}

int simulate(struct task *t, int n, int ticks, int pid)
{
    int count = 0;

    while (ticks--) {
        struct task *cur = pick_next(t, n);

        if (!cur)
            break;
        charge(cur);
        count += cur->pid == pid;
    }
    return count;
}
