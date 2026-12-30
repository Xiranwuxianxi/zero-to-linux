#include "check.h"
#include PRACTICE

static void check_buddy_of(void)
{
    EXPECT(buddy_of(8, 0), 9);
    EXPECT(buddy_of(9, 0), 8);
    EXPECT(buddy_of(8, 3), 0);
    EXPECT(buddy_of(0, 3), 8);
    EXPECT(buddy_of(16, 2), 20);
}
static void check_size_to_order(void)
{
    EXPECT(size_to_order(1), 0);
    EXPECT(size_to_order(4096), 0);
    EXPECT(size_to_order(4097), 1);
    EXPECT(size_to_order(20000), 3);
}
static void check_buddy_alloc(void)
{
    int f[11] = { [3] = 1 };
    EXPECT(buddy_alloc(f, 0), 1);           /* 8 页拆成 4 + 2 + 1 + 给出去的 1 */
    EXPECT(f[3], 0);
    EXPECT(f[2], 1);
    EXPECT(f[1], 1);
    EXPECT(f[0], 1);
    EXPECT(buddy_alloc(f, 2), 1);
    EXPECT(f[2], 0);
    EXPECT(f[1], 1);
    EXPECT(buddy_alloc(f, 2), 0);
    EXPECT(f[1], 1);
}
static void check_free_list(void)
{
    u64 a[4], b[4];
    void *head = NULL;
    EXPECT(pop_free(&head) == NULL, 1);
    push_free(&head, a);
    push_free(&head, b);
    EXPECT(pop_free(&head) == b, 1);
    EXPECT(pop_free(&head) == a, 1);
    EXPECT(pop_free(&head) == NULL, 1);
}
int main(void)
{
    CHECK(buddy_of);
    CHECK(size_to_order);
    CHECK(buddy_alloc);
    CHECK(free_list);
    return checks_failed;
}
