#include "check.h"
#include PRACTICE

static void check_next_part(void)
{
    char n[32];
    const char *p = next_part("/bin//ls/", n);
    EXPECT_STR(n, "bin");
    p = next_part(p, n);
    EXPECT_STR(n, "ls");
    EXPECT(next_part(p, n) == NULL, 1);
    EXPECT(next_part("", n) == NULL, 1);
}
static void check_hex8(void)
{
    EXPECT(hex8("0000001F"), 31);
    EXPECT(hex8("deadBEEFxx"), 0xdeadbeefu);
}
static void check_cpio_entry_size(void)
{
    EXPECT(cpio_entry_size(2, 0), 112);
    EXPECT(cpio_entry_size(3, 1), 120);
    EXPECT(cpio_entry_size(10, 41), 164);
}
int main(void)
{
    CHECK(next_part);
    CHECK(hex8);
    CHECK(cpio_entry_size);
    return checks_failed;
}
