#include "check.h"
#include PRACTICE

static void check_charge(void)
{
    struct task a = { .weight = 1024 }, b = { .weight = 2048, .vruntime = 10 };
    charge(&a);
    charge(&b);
    EXPECT(a.vruntime, 1024);
    EXPECT(b.vruntime, 522);
}
static void check_pick_next(void)
{
    struct task t[] = { { 1, true, 1024, 50 }, { 2, false, 1024, 1 }, { 3, true, 1024, 20 } };
    EXPECT(pick_next(t, 3)->pid, 3);
    t[0].runnable = t[2].runnable = false;
    EXPECT(pick_next(t, 3) == NULL, 1);
}
static void check_simulate(void)
{
    struct task t[] = { { 1, true, 1024, 0 }, { 2, true, 2048, 0 }, { 3, false, 1024, 0 } };
    int n = simulate(t, 3, 3000, 2);
    EXPECT(n >= 1990 && n <= 2010, 1);      /* 权重两倍，拿到三分之二 */
}
int main(void)
{
    CHECK(charge);
    CHECK(pick_next);
    CHECK(simulate);
    return checks_failed;
}
