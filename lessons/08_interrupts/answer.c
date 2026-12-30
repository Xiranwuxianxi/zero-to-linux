struct idt_entry {
    u16 offset_low, selector;
    u8  ist, attr;
    u16 offset_mid;
    u32 offset_high, zero;
};

struct idt_entry make_gate(u64 addr, int dpl)
{
    return (struct idt_entry){
        .offset_low  = addr,
        .selector    = 0x10,
        .attr        = 0x8e | dpl << 5,
        .offset_mid  = addr >> 16,
        .offset_high = addr >> 32,
    };
}

u64 gate_addr(struct idt_entry e)
{
    return e.offset_low | (u64)e.offset_mid << 16 | (u64)e.offset_high << 32;
}

bool has_error_code(int vec)
{
    return vec == 8 || (vec >= 10 && vec <= 14) || vec == 17 || vec == 21 || vec == 29 || vec == 30;
}
