/* 第 9 课练习 */

/* 一块内存从第 pfn 页开始，大小 2^order 页。它的伙伴从第几页开始？ */
u64 buddy_of(u64 pfn, int order)
{
    TODO();
}

/* 要 bytes 字节，至少需要几阶（2^几 页，每页 4096 字节）？ */
int size_to_order(u64 bytes)
{
    TODO();
}

/* free_blocks[n] 是大小为 2^n 页的空闲块有几个（n 从 0 到 10）。
 * 要一块 2^order 页的：把计数改成分配之后的样子，成功返回 true。
 * 没有刚好的就拆更大的，每拆一次，留下的一半进入低一阶。 */
bool buddy_alloc(int free_blocks[11], int order)
{
    TODO();
}

/* slab 的空闲链：每个空闲块的开头 8 个字节存着下一块的地址 */
void push_free(void **head, void *obj)
{
    TODO();
}
/* 取出第一块；空了返回 NULL */
void *pop_free(void **head)
{
    TODO();
}
