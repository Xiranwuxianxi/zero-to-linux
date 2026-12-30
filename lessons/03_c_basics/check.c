#include "check.h"
#include PRACTICE

static void check_max3(void)
{
    EXPECT(max3(1, 2, 3), 3);
    EXPECT(max3(9, 2, 3), 9);
    EXPECT(max3(-5, -1, -9), -1);
}
static void check_count_char(void)
{
    EXPECT(count_char("banana", 'a'), 3);
    EXPECT(count_char("", 'a'), 0);
}
static void check_swap(void)
{
    int a = 1, b = 2;
    swap(&a, &b);
    EXPECT(a, 2);
    EXPECT(b, 1);
}
static void check_copy_string(void)
{
    char buf[16];
    memset(buf, 'x', sizeof(buf));
    EXPECT(copy_string(buf, "linux"), 5);
    EXPECT_STR(buf, "linux");
    EXPECT(buf[6], 'x');
}
static void check_reverse(void)
{
    int a[] = { 1, 2, 3, 4 }, b[] = { 7 };
    reverse(a, 4);
    EXPECT(a[0], 4);
    EXPECT(a[1], 3);
    EXPECT(a[3], 1);
    reverse(b, 1);
    EXPECT(b[0], 7);
}
int main(void)
{
    CHECK(max3);
    CHECK(count_char);
    CHECK(swap);
    CHECK(copy_string);
    CHECK(reverse);
    return checks_failed;
}
