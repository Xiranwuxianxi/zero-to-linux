#include "check.h"
#include PRACTICE

static void check_read_le32(void)
{
    u8 b[] = { 0x78, 0x56, 0x34, 0x12 }, c[] = { 0, 0, 0, 0xff };
    EXPECT(read_le32(b), 0x12345678);
    EXPECT(read_le32(c), 0xff000000u);
}
static void check_lea_calc(void) { EXPECT(lea_calc(10, 3), 27); EXPECT(lea_calc(-1, 0), 4); }
static void check_raw_write(void)
{
    int p[2];
    char buf[8] = { 0 };
    EXPECT(pipe(p), 0);
    EXPECT(raw_write(p[1], "hello", 5), 5);
    EXPECT(read(p[0], buf, sizeof(buf)), 5);
    EXPECT_STR(buf, "hello");
    EXPECT(raw_write(999, "x", 1), -9);         /* 没有这个文件描述符：-EBADF */
}
int main(void)
{
    CHECK(read_le32);
    CHECK(lea_calc);
    CHECK(raw_write);
    return checks_failed;
}
