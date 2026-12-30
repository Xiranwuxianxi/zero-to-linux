/* 第 10 课：页表、地址空间、按需分配和写时复制。 */
#include "kernel.h"

extern pte_t boot_pml4[];       /* boot.S 里建的顶级页表（低地址） */
static pte_t *kernel_pgd;

/* 从 pgd 出发走四级页表，返回最后一级表项的地址。
 * alloc 为真时，中间缺的页表当场补上。 */
pte_t *walk(pte_t *pgd, u64 va, bool alloc)
{
    pte_t *table = pgd;

    for (int shift = 39; shift > 12; shift -= 9) {
        pte_t *e = &table[va >> shift & 511];       /* 每级用 9 位做下标 */

        if (!(*e & PTE_P)) {
            void *page = alloc ? get_free_page() : NULL;
            if (!page)
                return NULL;
            *e = __pa(page) | PTE_P | PTE_W | PTE_U;
        }
        table = __va(PTE_ADDR(*e));
    }
    return &table[va >> 12 & 511];
}

int map_page(pte_t *pgd, u64 va, u64 pa, u64 prot)
{
    pte_t *e = walk(pgd, va, true);

    if (!e)
        return -ENOMEM;
    *e = pa | prot | PTE_P;
    asm volatile("invlpg (%0)" : : "r"(va) : "memory");     /* 清掉 CPU 缓存的旧翻译 */
    return 0;
}

struct mm_struct *mm_alloc(void)
{
    struct mm_struct *mm = kmalloc(sizeof(*mm));

    if (!mm)
        return NULL;
    mm->users = 1;
    mm->pgd = get_free_page();
    if (!mm->pgd) {
        kfree(mm);
        return NULL;
    }
    /* 高一半是内核，所有进程共用；低一半是用户，各不相同 */
    memcpy(mm->pgd + 256, kernel_pgd + 256, 256 * sizeof(pte_t));
    return mm;
}

struct vma *vma_add(struct mm_struct *mm, u64 start, u64 end, int flags)
{
    struct vma *v = kmalloc(sizeof(*v));

    if (!v)
        return NULL;
    v->start = start;
    v->end = end;
    v->flags = flags;
    v->next = mm->vmas;
    mm->vmas = v;
    return v;
}

struct vma *vma_find(struct mm_struct *mm, u64 addr)
{
    for (struct vma *v = mm->vmas; v; v = v->next)
        if (addr >= v->start && addr < v->end)
            return v;
    return NULL;
}

static u64 vma_prot(struct vma *v)
{
    return PTE_U | (v->flags & VM_WRITE ? PTE_W : 0) | (v->flags & VM_EXEC ? 0 : PTE_NX);
}

/* 缺页处理。返回 0 表示修好了，可以重新执行出错的指令。 */
int handle_mm_fault(struct mm_struct *mm, u64 addr, bool write)
{
    struct vma *v = vma_find(mm, addr);

    if (!v || (write && !(v->flags & VM_WRITE)))
        return -EFAULT;                     /* 真的越界了，或者写了只读的地方 */

    addr = PAGE_ALIGN_DOWN(addr);
    pte_t *e = walk(mm->pgd, addr, true);
    if (!e)
        return -ENOMEM;

    if (!(*e & PTE_P)) {                    /* 情况一：第一次碰到，给一页新的 */
        void *page = get_free_page();
        if (!page)
            return -ENOMEM;
        return map_page(mm->pgd, addr, __pa(page), vma_prot(v));
    }
    if (write && !(*e & PTE_W)) {           /* 情况二：写时复制 */
        struct page *old = phys_to_page(PTE_ADDR(*e));

        if (old->refcount == 1)             /* 别人都不用了，直接改成可写 */
            return map_page(mm->pgd, addr, PTE_ADDR(*e), vma_prot(v));
        void *page = get_free_page();
        if (!page)
            return -ENOMEM;
        memcpy(page, page_address(old), PAGE_SIZE);
        put_page(old);
        return map_page(mm->pgd, addr, __pa(page), vma_prot(v));
    }
    return 0;
}

/* fork 用：复制地址空间，但不复制内容，双方先共享只读页 */
struct mm_struct *mm_copy(struct mm_struct *old)
{
    struct mm_struct *mm = mm_alloc();

    if (!mm)
        return NULL;
    mm->brk_start = old->brk_start;
    mm->brk = old->brk;
    for (struct vma *v = old->vmas; v; v = v->next) {
        if (!vma_add(mm, v->start, v->end, v->flags))
            goto fail;
        for (u64 va = v->start; va < v->end; va += PAGE_SIZE) {
            pte_t *e = walk(old->pgd, va, false);

            if (!e || !(*e & PTE_P))
                continue;
            *e &= ~PTE_W;                   /* 谁先写，谁触发缺页，谁去复制 */
            pte_t *n = walk(mm->pgd, va, true);
            if (!n)
                goto fail;
            *n = *e;
            phys_to_page(PTE_ADDR(*e))->refcount++;
        }
    }
    mm_switch(old);                         /* 重新加载 cr3，让“改成只读”生效 */
    return mm;
fail:
    mm_put(mm);
    mm_switch(old);
    return NULL;
}

static void free_table(pte_t *table, int level)
{
    for (int i = 0; i < (level == 4 ? 256 : 512); i++) {    /* 顶级只清用户那一半 */
        if (!(table[i] & PTE_P))
            continue;
        if (level > 1)
            free_table(__va(PTE_ADDR(table[i])), level - 1);
        else
            put_page(phys_to_page(PTE_ADDR(table[i])));
    }
    put_page(virt_to_page(table));
}

void mm_put(struct mm_struct *mm)
{
    if (!mm || --mm->users)
        return;
    free_table(mm->pgd, 4);
    while (mm->vmas) {
        struct vma *v = mm->vmas;
        mm->vmas = v->next;
        kfree(v);
    }
    kfree(mm);
}

void mm_switch(struct mm_struct *mm)
{
    pte_t *pgd = mm ? mm->pgd : kernel_pgd;

    asm volatile("movq %0, %%cr3" : : "r"(__pa(pgd)) : "memory");
}

void vm_init(void)
{
    kernel_pgd = __va(boot_pml4);
    kernel_pgd[0] = 0;          /* 启动时的低地址映射用完了，去掉。以后访问空指针会报错 */
    mm_switch(NULL);
}
