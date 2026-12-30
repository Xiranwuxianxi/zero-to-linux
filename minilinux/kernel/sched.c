/* 第 11 课：进程与调度。总是挑虚拟运行时间（vruntime）最小的来运行。 */
#include "kernel.h"

static struct task_struct idle_task;        /* 0 号进程：没人可跑时轮到它 */
struct task_struct *current = &idle_task;
LIST_HEAD(all_tasks);
static LIST_HEAD(run_queue);
static u64 min_vruntime;
static int next_pid;
volatile bool need_resched;

extern void switch_to(struct task_struct *prev, struct task_struct *next);
extern void kthread_start(void);
extern char boot_stack[];

void sched_init(void)
{
    idle_task.weight = 1024;
    strlcpy(idle_task.comm, "idle", sizeof(idle_task.comm));
    idle_task.stack = boot_stack;
    INIT_LIST_HEAD(&idle_task.child_wait.head);
    INIT_LIST_HEAD(&idle_task.wait_list);
    list_add_tail(&idle_task.tasks, &all_tasks);
}

struct task_struct *task_alloc(const char *name)
{
    struct task_struct *t = kmalloc(sizeof(*t));

    if (!t)
        return NULL;
    t->stack = kmalloc(PAGE_SIZE << STACK_ORDER);
    if (!t->stack) {
        kfree(t);
        return NULL;
    }
    strlcpy(t->comm, name, sizeof(t->comm));
    t->weight = 1024;
    t->parent = current;
    INIT_LIST_HEAD(&t->run_list);
    INIT_LIST_HEAD(&t->wait_list);
    INIT_LIST_HEAD(&t->child_wait.head);

    u64 flags = local_irq_save();
    t->pid = ++next_pid;
    t->state = TASK_INTERRUPTIBLE;          /* 还没准备好，等 wake_up_process */
    list_add_tail(&t->tasks, &all_tasks);
    local_irq_restore(flags);
    return t;
}

void wake_up_process(struct task_struct *t)
{
    u64 flags = local_irq_save();

    if (t->state == TASK_INTERRUPTIBLE) {
        t->state = TASK_RUNNING;
        t->wake_at = 0;
        /* 睡了很久的进程 vruntime 很小，不调整的话它会长时间霸占 CPU */
        t->vruntime = MAX(t->vruntime, min_vruntime);
        list_add_tail(&t->run_list, &run_queue);
        if (current == &idle_task || t->vruntime < current->vruntime)
            need_resched = true;
    }
    local_irq_restore(flags);
}

struct task_struct *kthread_run(void (*fn)(void *), void *arg, const char *name)
{
    struct task_struct *t = task_alloc(name);

    if (!t)
        return NULL;
    /* 伪造一个“刚被切走”的栈，switch_to 就能把它当成老进程切进来 */
    u64 *sp = (u64 *)((char *)t->stack + (PAGE_SIZE << STACK_ORDER));
    *--sp = 0;                              /* 对齐用 */
    *--sp = (u64)kthread_start;             /* ret 会跳到这里 */
    *--sp = 0;                              /* rbp */
    *--sp = (u64)fn;                        /* rbx */
    *--sp = (u64)arg;                       /* r12 */
    *--sp = 0;                              /* r13 */
    *--sp = 0;                              /* r14 */
    *--sp = 0;                              /* r15 */
    t->ksp = (u64)sp;
    wake_up_process(t);
    return t;
}

static struct task_struct *pick_next_task(void)
{
    struct task_struct *t, *best = NULL;

    list_for_each_entry(t, &run_queue, run_list)
        if (!best || t->vruntime < best->vruntime)
            best = t;
    return best ? best : &idle_task;
}

void schedule(void)
{
    u64 flags = local_irq_save();
    struct task_struct *prev = current, *next;

    need_resched = false;
    if (prev->state == TASK_RUNNING && prev != &idle_task)
        list_add_tail(&prev->run_list, &run_queue);     /* 还想跑，回去排队 */

    next = pick_next_task();
    if (next != &idle_task) {
        list_del(&next->run_list);
        min_vruntime = MAX(min_vruntime, next->vruntime);
    }
    if (next != prev) {
        current = next;
        set_kernel_stack((u64)next->stack + (PAGE_SIZE << STACK_ORDER));
        mm_switch(next->mm);
        switch_to(prev, next);              /* 下次再轮到 prev 时，从这里接着执行 */
    }
    local_irq_restore(flags);
}

/* 每次时钟中断调用一次 */
void sched_tick(void)
{
    struct task_struct *t;

    list_for_each_entry(t, &all_tasks, tasks)   /* 叫醒睡到点的 */
        if (t->state == TASK_INTERRUPTIBLE && t->wake_at && jiffies >= t->wake_at)
            wake_up_process(t);

    current->ticks++;
    if (current == &idle_task)
        return;
    /* 权重大的，虚拟时间走得慢，于是能多跑一会儿 */
    current->vruntime += 1024 * 1024 / current->weight;
    if (!list_empty(&run_queue) && pick_next_task()->vruntime < current->vruntime)
        need_resched = true;
}

void msleep(u64 ms)
{
    u64 flags = local_irq_save();

    current->wake_at = jiffies + ms * HZ / 1000 + 1;
    current->state = TASK_INTERRUPTIBLE;
    schedule();
    local_irq_restore(flags);
}

void do_exit(int code)
{
    struct task_struct *t, *reaper = &idle_task;

    BUG_ON(current == &idle_task);
    if (current->pid == 1)
        panic("1 号进程退出了，退出状态 0x%x", code);
#if LESSON >= 14
    for (int i = 0; i < NR_OPEN; i++)
        if (current->files[i])
            file_put(current->files[i]);
#endif
    local_irq_disable();
    if (current->mm) {
        struct mm_struct *mm = current->mm;
        current->mm = NULL;
        mm_switch(NULL);                    /* 先离开这套页表，再拆掉它 */
        mm_put(mm);
    }
    list_for_each_entry(t, &all_tasks, tasks)
        if (t->pid == 1)
            reaper = t;
    list_for_each_entry(t, &all_tasks, tasks)
        if (t->parent == current)
            t->parent = reaper;             /* 孤儿交给 1 号进程 */

    current->exit_code = code;
    current->state = TASK_ZOMBIE;           /* 变成僵尸，等父进程来收 */
#if LESSON >= 12
    wake_up(&current->parent->child_wait);
    wake_up(&reaper->child_wait);
#endif
    schedule();
    panic("僵尸又活了");
}

/* 0 号进程的循环：收掉自己名下的僵尸，没事就让 CPU 休息 */
void cpu_idle(void)
{
    for (;;) {
        struct task_struct *t, *n;

        local_irq_disable();
        list_for_each_entry_safe(t, n, &all_tasks, tasks)
            if (t->state == TASK_ZOMBIE && t->parent == &idle_task) {
                list_del(&t->tasks);
                kfree(t->stack);
                kfree(t);
            }
        if (list_empty(&run_queue))
            asm volatile("sti; hlt");       /* 停到下一次中断 */
        else
            schedule();
        local_irq_enable();
    }
}
