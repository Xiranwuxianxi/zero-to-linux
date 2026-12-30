#include "check.h"
#include PRACTICE

static void check_set_bit(void)   { EXPECT(set_bit(0, 3), 8); EXPECT(set_bit(1, 63), (1ULL << 63) | 1); }
static void check_clear_bit(void) { EXPECT(clear_bit(15, 1), 13); EXPECT(clear_bit(~0ULL, 40), ~(1ULL << 40)); }
static void check_align_up(void)
{
    EXPECT(align_up(5000, 4096), 8192);
    EXPECT(align_up(4096, 4096), 4096);
    EXPECT(align_up(1, 16), 16);
}
static void check_list_add_tail(void)
{
    struct list_head h = { &h, &h }, a, b;
    list_add_tail(&a, &h);
    list_add_tail(&b, &h);
    EXPECT(h.next == &a, 1);
    EXPECT(a.next == &b, 1);
    EXPECT(b.next == &h, 1);
    EXPECT(h.prev == &b, 1);
    EXPECT(b.prev == &a, 1);
}
static void check_task_of(void)
{
    struct task t = { .pid = 7, .prio = 3 };
    EXPECT(task_of(&t.node) == &t, 1);
}
static void check_sum_pids(void)
{
    struct list_head h = { &h, &h };
    struct task t[3] = { { .pid = 1 }, { .pid = 20 }, { .pid = 300 } };
    EXPECT(sum_pids(&h), 0);
    for (int i = 0; i < 3; i++)
        list_add_tail(&t[i].node, &h);
    EXPECT(sum_pids(&h), 321);
}
static int twice(int x) { return 2 * x; }
static void check_call_read(void)
{
    struct ops a = { twice }, b = { 0 };
    EXPECT(call_read(&a, 21), 42);
    EXPECT(call_read(&b, 21), -22);
}
int main(void)
{
    CHECK(set_bit);
    CHECK(clear_bit);
    CHECK(align_up);
    CHECK(list_add_tail);
    CHECK(task_of);
    CHECK(sum_pids);
    CHECK(call_read);
    return checks_failed;
}
