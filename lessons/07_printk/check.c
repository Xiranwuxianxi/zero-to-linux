#include "check.h"
#include PRACTICE

static void check_fmt_uint(void)
{
    char b[80];
    EXPECT(fmt_uint(b, 1234, 10), 4);
    EXPECT_STR(b, "1234");
    fmt_uint(b, 255, 16);
    EXPECT_STR(b, "ff");
    fmt_uint(b, 0, 10);
    EXPECT_STR(b, "0");
    fmt_uint(b, ~0ULL, 16);
    EXPECT_STR(b, "ffffffffffffffff");
}
static void check_mini_format(void)
{
    char b[80];
    mini_format(b, "pid=%d code=%d 100%%", (int[]){ 42, -7 });
    EXPECT_STR(b, "pid=42 code=-7 100%");
    mini_format(b, "%d", (int[]){ -2147483647 - 1 });
    EXPECT_STR(b, "-2147483648");
}
int main(void)
{
    CHECK(fmt_uint);
    CHECK(mini_format);
    return checks_failed;
}
