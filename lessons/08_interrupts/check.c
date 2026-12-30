#include "check.h"
#include PRACTICE

static void check_make_gate(void)
{
    struct idt_entry e = make_gate(0xffffffff80123456, 0);
    EXPECT(e.offset_low, 0x3456);
    EXPECT(e.offset_mid, 0x8012);
    EXPECT(e.offset_high, 0xffffffffu);
    EXPECT(e.selector, 0x10);
    EXPECT(e.attr, 0x8e);
    EXPECT(make_gate(0, 3).attr, 0xee);
}
static void check_gate_addr(void)
{
    struct idt_entry e = { .offset_low = 0xbbaa, .offset_mid = 0xddcc, .offset_high = 0x11223344 };
    EXPECT(gate_addr(e), 0x11223344ddccbbaa);
}
static void check_has_error_code(void)
{
    int n = 0;
    for (int i = 0; i < 256; i++)
        n += has_error_code(i);
    EXPECT(n, 10);
    EXPECT(has_error_code(14), 1);
    EXPECT(has_error_code(3), 0);
}
int main(void)
{
    CHECK(make_gate);
    CHECK(gate_addr);
    CHECK(has_error_code);
    return checks_failed;
}
