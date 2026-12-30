/* 第 8 课：段描述符、中断描述符表、异常处理、硬件中断和时钟。 */
#include "kernel.h"

/* ---------- GDT 和 TSS ---------- */
/* 64 位下段几乎不起作用了，但 CPU 仍然靠它区分内核态和用户态。
 * 编号和 Linux 一致：内核代码 0x10，内核数据 0x18，用户数据 0x2b，用户代码 0x33。 */
static u64 gdt[10] = {
    [2] = 0x00af9a000000ffff,   /* 内核代码 */
    [3] = 0x00cf92000000ffff,   /* 内核数据 */
    [5] = 0x00cff2000000ffff,   /* 用户数据：权限级别 3 */
    [6] = 0x00affa000000ffff,   /* 用户代码：权限级别 3 */
};                              /* [8][9] 留给 TSS */

/* TSS 里我们只用 rsp0：从用户态进内核时，CPU 自动换到这个栈 */
static struct {
    u32 reserved0;
    u64 rsp0, rsp1, rsp2;
    u64 reserved1, ist[7], reserved2;
    u16 reserved3, iomap_base;
} __attribute__((packed)) tss;

u64 kernel_rsp;                 /* 系统调用入口用的内核栈，和 rsp0 相同 */

void set_kernel_stack(u64 top)
{
    tss.rsp0 = top;
    kernel_rsp = top;
}

struct table_ptr { u16 limit; u64 base; } __attribute__((packed));

static void gdt_init(void)
{
    u64 base = (u64)&tss, limit = sizeof(tss) - 1;

    tss.iomap_base = sizeof(tss);
    gdt[8] = limit | (base & 0xffffff) << 16 | 0x89UL << 40 | (base >> 24 & 0xff) << 56;
    gdt[9] = base >> 32;

    struct table_ptr p = { sizeof(gdt) - 1, (u64)gdt };
    asm volatile("lgdt %0; ltr %w1" : : "m"(p), "r"(8 * 8));
}

/* ---------- IDT ---------- */
struct idt_entry {              /* 一项 16 字节，格式由 CPU 规定 */
    u16 offset_low, selector;
    u8  ist, attr;
    u16 offset_mid;
    u32 offset_high, zero;
};
static struct idt_entry idt[256];
extern char trap_stubs[];

static void idt_set(int vec, u64 addr, int dpl)
{
    idt[vec] = (struct idt_entry){
        .offset_low  = addr,
        .selector    = KERNEL_CS,
        .attr        = 0x8e | dpl << 5,     /* 存在 + 中断门；dpl = 谁可以主动触发 */
        .offset_mid  = addr >> 16,
        .offset_high = addr >> 32,
    };
}

/* ---------- 中断控制器（8259 PIC） ---------- */
static void (*irq_handlers[16])(struct pt_regs *);

static void pic_init(void)
{
    /* 默认的中断号会和 CPU 异常（0-31）撞车，改到 32-47 */
    outb(0x20, 0x11); outb(0xa0, 0x11);
    outb(0x21, 32);   outb(0xa1, 40);
    outb(0x21, 4);    outb(0xa1, 2);
    outb(0x21, 1);    outb(0xa1, 1);
    outb(0x21, 0xfb); outb(0xa1, 0xff);     /* 先全部屏蔽，只留级联线 */
}

void request_irq(int irq, void (*handler)(struct pt_regs *))
{
    u16 port = irq < 8 ? 0x21 : 0xa1;

    irq_handlers[irq] = handler;
    outb(port, inb(port) & ~(1 << (irq & 7)));  /* 清掉屏蔽位，放行 */
}

/* ---------- 时钟 ---------- */
volatile u64 jiffies;

static void timer_irq(struct pt_regs *regs)
{
    jiffies++;
#if LESSON >= 11
    sched_tick();
#endif
}

void timer_init(void)
{
    u16 div = 1193182 / HZ;     /* 时钟芯片每秒 1193182 次，数 div 次响一下 */

    outb(0x43, 0x34);
    outb(0x40, div & 0xff);
    outb(0x40, div >> 8);
    request_irq(0, timer_irq);
}

/* ---------- 总入口 ---------- */
static const char *const exc_names[] = {
    [0] = "除以零", [3] = "断点", [6] = "非法指令", [8] = "双重故障",
    [13] = "一般保护错误", [14] = "缺页",
};

static void die(struct pt_regs *r, u64 cr2)
{
    const char *name = r->vec < ARRAY_SIZE(exc_names) ? exc_names[r->vec] : NULL;

    if (!name)
        name = "异常";
#if LESSON >= 13
    if (user_mode(r)) {         /* 用户程序犯错：只结束它，内核没事 */
        printk("[%d %s] %s，已结束：ip=0x%lx 地址=0x%lx\n",
               current->pid, current->comm, name, r->ip, cr2);
        do_exit(11);
    }
#endif
    panic("%s (vec=%lu err=0x%lx)\n  ip=0x%lx sp=0x%lx 出错地址=0x%lx",
          name, r->vec, r->err, r->ip, r->sp, cr2);
}

void trap_handler(struct pt_regs *r)
{
    if (r->vec >= 32 && r->vec < 48) {      /* 硬件中断 */
        int irq = r->vec - 32;

        if (irq >= 8)
            outb(0xa0, 0x20);
        outb(0x20, 0x20);                   /* 告诉中断控制器：收到了 */
        if (irq_handlers[irq])
            irq_handlers[irq](r);
#if LESSON >= 11
        if (need_resched)                   /* 时间片用完，回去之前换人 */
            schedule();
#endif
        return;
    }
    if (r->vec == 3) {                      /* int3：打印一下，继续执行 */
        printk("断点：ip=0x%lx\n", r->ip);
        return;
    }

    u64 cr2 = 0;
    if (r->vec == 14) {
        asm volatile("movq %%cr2, %0" : "=r"(cr2));     /* 出错的地址 */
#if LESSON >= 11
        /* 也许只是还没分配：交给内存管理试试，成功就重新执行那条指令 */
        if (cr2 < TASK_SIZE && current->mm &&
            handle_mm_fault(current->mm, cr2, r->err & 2) == 0)
            return;
#endif
    }
    die(r, cr2);
}

void trap_init(void)
{
    gdt_init();
    for (int i = 0; i < 256; i++)
        idt_set(i, (u64)trap_stubs + i * 16, i == 3 ? 3 : 0);

    struct table_ptr p = { sizeof(idt) - 1, (u64)idt };
    asm volatile("lidt %0" : : "m"(p));
    pic_init();
}
