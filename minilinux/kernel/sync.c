/* 第 12 课：锁和等待队列。 */
#include "kernel.h"

/* xchg 是原子操作：写入新值和取回旧值一步完成，中间插不进别人。
 * 取回 0 说明刚才没人占，现在归我了；取回 1 说明有人，继续转圈等。 */
u64 spin_lock_irqsave(spinlock_t *l)
{
    u64 flags = local_irq_save();

    while (__atomic_exchange_n(&l->locked, 1, __ATOMIC_ACQUIRE))
        asm volatile("pause");
    return flags;
}

void spin_unlock_irqrestore(spinlock_t *l, u64 flags)
{
    __atomic_store_n(&l->locked, 0, __ATOMIC_RELEASE);
    local_irq_restore(flags);
}

void init_waitqueue(struct wait_queue *q)
{
    INIT_LIST_HEAD(&q->head);
}

void sleep_on(struct wait_queue *q)
{
    list_add_tail(&current->wait_list, &q->head);
    current->state = TASK_INTERRUPTIBLE;
    schedule();                             /* 让出 CPU，直到有人 wake_up */
    list_del(&current->wait_list);
}

void wake_up(struct wait_queue *q)
{
    u64 flags = local_irq_save();
    struct task_struct *t;

    list_for_each_entry(t, &q->head, wait_list)
        wake_up_process(t);
    local_irq_restore(flags);
}

/* 互斥锁：拿不到就去睡觉，适合要占用很久的场合 */
void mutex_lock(struct mutex *m)
{
    u64 flags = local_irq_save();

    while (m->locked)
        sleep_on(&m->wq);
    m->locked = true;
    local_irq_restore(flags);
}

void mutex_unlock(struct mutex *m)
{
    m->locked = false;
    wake_up(&m->wq);
}
