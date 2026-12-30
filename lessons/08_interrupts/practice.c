/* 第 8 课练习 */

struct idt_entry {
    u16 offset_low, selector;
    u8  ist, attr;
    u16 offset_mid;
    u32 offset_high, zero;
};

/* 填一项 IDT：处理函数地址 addr，代码段 0x10，dpl 是允许主动触发的最低权限 */
struct idt_entry make_gate(u64 addr, int dpl)
{
    TODO();
}

/* 反过来：从一项里把地址拼回来 */
u64 gate_addr(struct idt_entry e)
{
    TODO();
}

/* 这些异常 CPU 会自动压错误码：8、10-14、17、21、29、30。其他返回 false */
bool has_error_code(int vec)
{
    TODO();
}
