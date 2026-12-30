/* 第 12 课练习 */

typedef struct { int locked; } spinlock_t;

/* 用 __atomic_exchange_n(地址, 新值, __ATOMIC_ACQUIRE) 实现：它写入新值并返回旧值，一步完成 */
void spin_lock(spinlock_t *l)
{
    TODO();
}
/* 用 __atomic_store_n(地址, 新值, __ATOMIC_RELEASE) */
void spin_unlock(spinlock_t *l)
{
    TODO();
}

/* 环形缓冲区：head = 一共放进去多少个，tail = 一共取出来多少个，两者只增不减 */
#define RING_SIZE 8
struct ring { char buf[RING_SIZE]; unsigned head, tail; };

/* 放一个字符；满了返回 false */
bool ring_put(struct ring *r, char c)
{
    TODO();
}
/* 取一个字符放进 *c；空了返回 false */
bool ring_get(struct ring *r, char *c)
{
    TODO();
}
