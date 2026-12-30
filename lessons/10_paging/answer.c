int pt_index(u64 va, int level)
{
    return va >> (12 + 9 * (level - 1)) & 511;
}

u64 make_pte(u64 pa, bool write, bool user, bool noexec)
{
    return pa | 1 | (u64)write << 1 | (u64)user << 2 | (u64)noexec << 63;
}

u64 translate(u64 *pgd, u64 va)
{
    u64 *table = pgd;

    for (int level = 4; level >= 1; level--) {
        u64 e = table[pt_index(va, level)];

        if (!(e & 1))
            return 0;
        table = (u64 *)(e & 0x000ffffffffff000UL);
    }
    return (u64)table + (va & 4095);
}
