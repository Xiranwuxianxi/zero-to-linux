/* 第 15 课：复制进程，以及等待子进程结束。 */
#include "kernel.h"

extern char trap_return[];

int do_fork(struct pt_regs *regs)
{
    struct task_struct *t = task_alloc(current->comm);

    if (!t)
        return -ENOMEM;
    t->mm = mm_copy(current->mm);
    if (!t->mm) {
        u64 flags = local_irq_save();
        list_del(&t->tasks);
        local_irq_restore(flags);
        kfree(t->stack);
        kfree(t);
        return -ENOMEM;
    }
    for (int i = 0; i < NR_OPEN; i++)       /* 打开的文件是共用的，不是重新打开 */
        if (current->files[i])
            t->files[i] = file_get(current->files[i]);
    t->cwd = current->cwd;
    t->weight = current->weight;
    t->vruntime = current->vruntime;

    /* 子进程的内核栈：顶上放一份和父进程相同的寄存器，只改 rax */
    struct pt_regs *child = (struct pt_regs *)((char *)t->stack + (PAGE_SIZE << STACK_ORDER)) - 1;
    *child = *regs;
    child->ax = 0;                          /* fork 在子进程里返回 0 */

    u64 *sp = (u64 *)child;
    *--sp = (u64)trap_return;               /* 第一次被调度时，直接返回用户态 */
    for (int i = 0; i < 6; i++)
        *--sp = 0;                          /* switch_to 要弹出的 6 个寄存器 */
    t->ksp = (u64)sp;

    wake_up_process(t);
    return t->pid;                          /* 在父进程里返回子进程的编号 */
}

/* 找一个已经结束的孩子。没有孩子返回 -ECHILD，有但都没结束返回 0。 */
static int reap(int pid, int *status)
{
    struct task_struct *t;
    int ret = -ECHILD;

    list_for_each_entry(t, &all_tasks, tasks) {
        if (t->parent != current || t == current || (pid > 0 && t->pid != pid))
            continue;
        ret = 0;
        if (t->state == TASK_ZOMBIE) {
            ret = t->pid;
            *status = t->exit_code;
            list_del(&t->tasks);
            kfree(t->stack);
            kfree(t);
            break;
        }
    }
    return ret;
}

int do_wait(int pid, int *status)
{
    int ret;

    wait_event(current->child_wait, (ret = reap(pid, status)) != 0);
    return ret;
}
