/* 第 10 课练习 */

/* 虚拟地址 va 在第 level 级页表里的下标。level 4 是顶级，1 是最后一级 */
int pt_index(u64 va, int level)
{
    TODO();
}

/* 拼一个页表项：物理地址 pa（已经按页对齐）+ 存在位 + 可写、用户、不可执行 */
u64 make_pte(u64 pa, bool write, bool user, bool noexec)
{
    TODO();
}

/* 走完四级页表，返回 va 对应的物理地址；中途遇到不存在的项就返回 0。
 * 练习里把“物理地址”当成可以直接访问的指针用，所以 (u64 *)地址 就能读下一级。
 * 表项里第 12-51 位是地址，要用掩码 0x000ffffffffff000 取出来。 */
u64 translate(u64 *pgd, u64 va)
{
    TODO();
}
