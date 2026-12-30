/* 第 9 课：小块内存。从伙伴系统拿一整页，切成同样大小的小块。 */
#include "kernel.h"

static const u16 sizes[] = { 32, 64, 128, 256, 512, 1024, 2048 };
static void *freelist[ARRAY_SIZE(sizes)];   /* 每种大小一条空闲链，指针就存在空闲块里 */

void *kmalloc(size_t size)
{
    size_t i = 0;

    while (i < ARRAY_SIZE(sizes) && sizes[i] < size)
        i++;
    if (i == ARRAY_SIZE(sizes)) {           /* 太大，直接要整页 */
        int order = 0;
        while ((PAGE_SIZE << order) < size)
            order++;
        struct page *p = order <= MAX_ORDER ? alloc_pages(order) : NULL;
        return p ? memset(page_address(p), 0, PAGE_SIZE << order) : NULL;
    }

    u64 flags = local_irq_save();
    if (!freelist[i]) {                     /* 用完了：要一页，切开串起来 */
        struct page *p = alloc_pages(0);
        if (!p) {
            local_irq_restore(flags);
            return NULL;
        }
        p->slab_size = sizes[i];
        char *base = page_address(p);
        for (size_t off = 0; off + sizes[i] <= PAGE_SIZE; off += sizes[i]) {
            *(void **)(base + off) = freelist[i];   /* 空闲块的开头存“下一块在哪” */
            freelist[i] = base + off;
        }
    }
    void *obj = freelist[i];
    freelist[i] = *(void **)obj;
    local_irq_restore(flags);
    return memset(obj, 0, sizes[i]);
}

void kfree(void *obj)
{
    if (!obj)
        return;
    struct page *p = virt_to_page(obj);

    if (!p->slab_size) {                    /* 整页分配的 */
        free_pages(p, p->order);
        return;
    }
    size_t i = 0;
    while (sizes[i] != p->slab_size)
        i++;
    u64 flags = local_irq_save();
    *(void **)obj = freelist[i];
    freelist[i] = obj;
    local_irq_restore(flags);
}
