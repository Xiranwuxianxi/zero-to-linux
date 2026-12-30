#include "check.h"
#include PRACTICE

static void feed(struct line *l, const char *s)
{
    while (*s)
        line_input(l, *s++);
}
static void check_line_input(void)
{
    struct line a = { .len = 0 }, b = { .len = 0 }, c = { .len = 0 };
    feed(&a, "\177lx\177s\rzzz");
    EXPECT(a.done, 1);
    EXPECT_STR(a.buf, "ls");
    feed(&b, "0123456789abcdefgh\n");
    EXPECT_STR(b.buf, "0123456789abcde");
    feed(&c, "\n");
    EXPECT_STR(c.buf, "");
}
static void check_read_from(void)
{
    char b[8] = { 0 };
    long pos = 0;
    EXPECT(read_from(b, 4, &pos, "hello", 5), 4);
    EXPECT(memcmp(b, "hell", 4), 0);
    EXPECT(read_from(b, 4, &pos, "hello", 5), 1);
    EXPECT(b[0], 'o');
    EXPECT(read_from(b, 4, &pos, "hello", 5), 0);
    EXPECT(pos, 5);
}
int main(void)
{
    CHECK(line_input);
    CHECK(read_from);
    return checks_failed;
}
