#include <sched.h>

typedef struct { int locked; } spinlock_t;

void spin_lock(spinlock_t *l)
{
    while (__atomic_exchange_n(&l->locked, 1, __ATOMIC_ACQUIRE))
        sched_yield();          /* 用户态的锁：占着锁的线程可能被切走了，让一让它 */
}
void spin_unlock(spinlock_t *l)
{
    __atomic_store_n(&l->locked, 0, __ATOMIC_RELEASE);
}

#define RING_SIZE 8
struct ring { char buf[RING_SIZE]; unsigned head, tail; };

bool ring_put(struct ring *r, char c)
{
    if (r->head - r->tail == RING_SIZE)
        return false;
    r->buf[r->head++ % RING_SIZE] = c;
    return true;
}
bool ring_get(struct ring *r, char *c)
{
    if (r->head == r->tail)
        return false;
    *c = r->buf[r->tail++ % RING_SIZE];
    return true;
}
