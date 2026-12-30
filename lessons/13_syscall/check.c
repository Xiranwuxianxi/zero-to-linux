#include "check.h"
#include PRACTICE

static void check_is_error(void)
{
    EXPECT(is_error(-1), 1);
    EXPECT(is_error(-4095), 1);
    EXPECT(is_error(-4096), 0);
    EXPECT(is_error(0), 0);
}
static void check_libc_result(void)
{
    int e = 0;
    EXPECT(libc_result(5, &e), 5);
    EXPECT(e, 0);
    EXPECT(libc_result(-2, &e), -1);
    EXPECT(e, 2);
}
static void check_range_ok(void)
{
    EXPECT(range_ok(0x400000, 100), 1);
    EXPECT(range_ok(0x7fffffffeff0, 16), 1);
    EXPECT(range_ok(0x7fffffffeff0, 17), 0);
    EXPECT(range_ok(0x400000, ~0ULL), 0);
    EXPECT(range_ok(0xffffffff80000000, 8), 0);
}
static long add(long a, long b) { return a + b; }
static void check_dispatch(void)
{
    syscall_fn t[3] = { NULL, add, NULL };
    EXPECT(dispatch(t, 3, 1, 40, 2), 42);
    EXPECT(dispatch(t, 3, 0, 0, 0), -38);
    EXPECT(dispatch(t, 3, 3, 0, 0), -38);
    EXPECT(dispatch(t, 3, -1, 0, 0), -38);
}
int main(void)
{
    CHECK(is_error);
    CHECK(libc_result);
    CHECK(range_ok);
    CHECK(dispatch);
    return checks_failed;
}
