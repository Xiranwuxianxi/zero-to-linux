#include "check.h"
#include PRACTICE

static void check_pt_index(void)
{
    EXPECT(pt_index(0xffff888000000000, 4), 273);
    EXPECT(pt_index(0xffffffff80000000, 4), 511);
    EXPECT(pt_index(0xffffffff80000000, 3), 510);
    EXPECT(pt_index(0x401000, 2), 2);
    EXPECT(pt_index(0x401000, 1), 1);
}
static void check_make_pte(void)
{
    EXPECT(make_pte(0x5000, true, false, false), 0x5003);
    EXPECT(make_pte(0x5000, false, true, true), 0x8000000000005005);
}
static void check_translate(void)
{
    u64 *t[4], va = 0x7f1234567abc;
    for (int i = 0; i < 4; i++)
        t[i] = memset(aligned_alloc(4096, 4096), 0, 4096);
    t[0][va >> 39 & 511] = (u64)t[1] | 7;
    t[1][va >> 30 & 511] = (u64)t[2] | 7;
    t[2][va >> 21 & 511] = (u64)t[3] | 7;
    EXPECT(translate(t[0], va), 0);
    t[3][va >> 12 & 511] = 0x9000 | 7 | 1UL << 63;
    EXPECT(translate(t[0], va), 0x9abc);
    EXPECT(translate(t[0], 0x1000), 0);
}
int main(void)
{
    CHECK(pt_index);
    CHECK(make_pte);
    CHECK(translate);
    return checks_failed;
}
