/* 第 9 课：伙伴系统。空闲内存按 2 的幂次大小分组，拆开和合并都很快。 */
#include "kernel.h"

struct page *mem_map;                       /* 每个物理页一个 struct page */
static u64 max_pfn;                         /* 物理页的总数（含空洞） */
u64 total_pages;
static struct list_head free_area[MAX_ORDER + 1];   /* free_area[n]：大小为 2^n 页的空闲块 */
static u64 free_count[MAX_ORDER + 1];
extern char _kernel_end[];

static void add_block(struct page *p, int order)
{
    p->order = order;
    p->free = true;
    list_add(&p->list, &free_area[order]);
    free_count[order]++;
}
static void del_block(struct page *p)
{
    p->free = false;
    list_del(&p->list);
    free_count[p->order]--;
}

struct page *alloc_pages(int order)
{
    u64 flags = local_irq_save();
    struct page *p = NULL;
    int o;

    for (o = order; o <= MAX_ORDER; o++)    /* 从刚好够大的开始往上找 */
        if (!list_empty(&free_area[o]))
            break;
    if (o <= MAX_ORDER) {
        p = list_first_entry(&free_area[o], struct page, list);
        del_block(p);
        while (o > order) {                 /* 太大就对半拆，后一半放回去 */
            o--;
            add_block(p + (1UL << o), o);
        }
        p->order = order;
        p->refcount = 1;
        p->slab_size = 0;
    }
    local_irq_restore(flags);
    return p;
}

void free_pages(struct page *p, int order)
{
    u64 flags = local_irq_save();
    u64 pfn = page_to_pfn(p);

    BUG_ON(p->free);                        /* 同一块释放了两次 */
    while (order < MAX_ORDER) {
        u64 buddy = pfn ^ (1UL << order);   /* 伙伴：只有第 order 位不同 */
        struct page *b = mem_map + buddy;

        if (buddy >= max_pfn || !b->free || b->order != order)
            break;                          /* 伙伴不空闲，或者被拆小了 */
        del_block(b);
        pfn &= buddy;                       /* 合并后的起点是靠前的那个 */
        order++;
    }
    add_block(mem_map + pfn, order);
    local_irq_restore(flags);
}

void *get_free_page(void)
{
    struct page *p = alloc_pages(0);

    return p ? memset(page_address(p), 0, PAGE_SIZE) : NULL;
}

void put_page(struct page *p)
{
    BUG_ON(p->refcount <= 0);
    if (--p->refcount == 0)
        free_pages(p, p->order);
}

u64 nr_free_pages(void)
{
    u64 n = 0;

    for (int i = 0; i <= MAX_ORDER; i++)
        n += free_count[i] << i;
    return n;
}

void page_alloc_init(void)
{
    struct boot_memmap *map = __va(boot_info->memmap);
    u64 initrd_start = 0, initrd_end = 0;

    for (int i = 0; i <= MAX_ORDER; i++)
        INIT_LIST_HEAD(&free_area[i]);

    if (boot_info->nr_modules) {
        struct boot_module *m = __va(boot_info->modlist);
        initrd_start = PAGE_ALIGN_DOWN(m->addr);
        initrd_end = PAGE_ALIGN(m->addr + m->size);
    }
    for (u32 i = 0; i < boot_info->memmap_entries; i++) {
        u64 end = MIN(map[i].addr + map[i].size, 1UL << 30);    /* 启动页表只映射了 1GB */

        if (map[i].type == 1 && map[i].addr < end)
            max_pfn = MAX(max_pfn, end >> PAGE_SHIFT);
    }

    /* 还没有分配器，mem_map 自己放哪？直接放在内核后面。 */
    u64 map_start = PAGE_ALIGN(__pa(_kernel_end));
    u64 map_end = PAGE_ALIGN(map_start + max_pfn * sizeof(struct page));
    BUG_ON(initrd_start && initrd_start < map_end);
    mem_map = __va(map_start);
    memset(mem_map, 0, map_end - map_start);

    for (u32 i = 0; i < boot_info->memmap_entries; i++) {
        if (map[i].type != 1)
            continue;
        for (u64 pa = PAGE_ALIGN(map[i].addr); pa + PAGE_SIZE <= map[i].addr + map[i].size; pa += PAGE_SIZE) {
            if (pa < map_end || pa >> PAGE_SHIFT >= max_pfn)
                continue;                   /* 前 1MB、内核和 mem_map 自己 */
            if (pa >= initrd_start && pa < initrd_end)
                continue;                   /* initramfs 还没解包 */
            free_pages(phys_to_page(pa), 0);
            total_pages++;
        }
    }
    printk("内存：可用 %lu MB，共 %lu 页\n", total_pages * 4 / 1024, total_pages);
}
