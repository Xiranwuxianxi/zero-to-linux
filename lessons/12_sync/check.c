#include "check.h"
#include <pthread.h>
#include PRACTICE

static spinlock_t lock;
static volatile long counter;
static void *worker(void *arg)
{
    for (int i = 0; i < 50000; i++) {
        spin_lock(&lock);
        counter = counter + 1;
        spin_unlock(&lock);
    }
    return NULL;
}
static void check_spinlock(void)
{
    pthread_t t[4];
    for (int i = 0; i < 4; i++)
        pthread_create(&t[i], NULL, worker, NULL);
    for (int i = 0; i < 4; i++)
        pthread_join(t[i], NULL);
    EXPECT(counter, 200000);
}
static void check_ring(void)
{
    struct ring r = { .head = 0 };
    char c;
    EXPECT(ring_get(&r, &c), 0);
    for (int i = 0; i < 8; i++)
        EXPECT(ring_put(&r, 'a' + i), 1);
    EXPECT(ring_put(&r, 'x'), 0);
    EXPECT(ring_get(&r, &c), 1);
    EXPECT(c, 'a');
    EXPECT(ring_put(&r, 'y'), 1);
    for (int i = 1; i < 8; i++) {
        ring_get(&r, &c);
        EXPECT(c, 'a' + i);
    }
    EXPECT(ring_get(&r, &c), 1);
    EXPECT(c, 'y');
    r.head = r.tail = -4u;                  /* 计数器绕回 0 时也要正确 */
    for (int i = 0; i < 8; i++)
        EXPECT(ring_put(&r, i), 1);
    EXPECT(ring_put(&r, 9), 0);
}
int main(void)
{
    CHECK(spinlock);
    CHECK(ring);
    return checks_failed;
}
