/* 内核的 C 入口。每一课往 kmain 里加一个框架，对应 Linux 的 start_kernel。 */
#include "kernel.h"

struct boot_info *boot_info;

#if LESSON < 15
static void demo(void *unused);
#endif

void kmain(struct boot_info *info)
{
    boot_info = __va(info);
#if LESSON >= 7
    console_init();
    printk("\n迷你 Linux 启动，编译到第 %d 课\n", LESSON);
#endif
#if LESSON >= 8
    trap_init();                /* 出错时能说出原因 */
#endif
#if LESSON >= 9
    page_alloc_init();          /* 物理内存 */
#endif
#if LESSON >= 10
    vm_init();                  /* 虚拟内存 */
#endif
#if LESSON >= 11
    sched_init();               /* 调度器 */
#endif
#if LESSON >= 13
    syscall_init();             /* 系统调用入口 */
#endif
#if LESSON >= 14
    vfs_init();                 /* 根目录和 initramfs */
#endif
#if LESSON >= 16
    drivers_init();             /* 键盘输入、/dev、/proc */
#endif
#if LESSON >= 8
    timer_init();
    local_irq_enable();         /* 一切就绪，开始接收中断 */
#endif

#if LESSON >= 15
    kthread_run(run_init, NULL, "init");    /* 1 号进程 */
    cpu_idle();
#elif LESSON >= 11
    kthread_run(demo, NULL, "demo");
    cpu_idle();
#else
    demo(NULL);
#endif
}

/* ========== 下面是每一课的演示 ========== */
#if LESSON < 15

static void finish(void)
{
#if LESSON >= 7
    printk("第 %d 课演示结束\n", LESSON);
#endif
    outw(0x604, 0x2000);        /* 让 QEMU 关机 */
    for (;;)
        asm volatile("hlt");
}

#if LESSON == 6
static void demo(void *unused)
{
    const char *s = "Hello from my kernel!\r\n";

    while (*s)
        outb(0x3f8, *s++);      /* 往串口送一个字节，就会显示在终端上 */
    finish();
}

#elif LESSON == 7
static void demo(void *unused)
{
    printk("十进制 %d，负数 %d，十六进制 0x%x\n", 42, -7, 255);
    printk("补零 [%05d]，字符串 [%-6s]，字符 %c\n", 42, "abc", 'Z');
    printk("kmain 的地址是 %p\n", kmain);
    finish();
}

#elif LESSON == 8
static void demo(void *unused)
{
    asm volatile("int3");               /* 主动触发断点异常 */
    printk("断点处理完，继续执行\n");

    u64 last = 0;
    while (last < 3) {
        asm volatile("hlt");            /* 睡到下一次中断 */
        if (jiffies / HZ > last) {
            last = jiffies / HZ;
            printk("过了 %lu 秒，时钟中断 %lu 次\n", last, jiffies);
        }
    }
    finish();
}

#elif LESSON == 9
static void demo(void *unused)
{
    u64 before = nr_free_pages();
    struct page *a = alloc_pages(0), *b = alloc_pages(3);

    printk("要 1 页：物理页号 %lu；要 8 页：物理页号 %lu\n", page_to_pfn(a), page_to_pfn(b));
    printk("空闲页 %lu -> %lu\n", before, nr_free_pages());
    free_pages(a, 0);
    free_pages(b, 3);
    printk("还回去以后 %lu，%s\n", nr_free_pages(), nr_free_pages() == before ? "一页不少" : "漏了！");

    char *p = kmalloc(20), *q = kmalloc(20);
    printk("kmalloc(20) 两次，地址相差 %ld 字节\n", p > q ? p - q : q - p);
    kfree(p);
    printk("释放后再要，%s\n", kmalloc(20) == p ? "拿到同一块" : "拿到另一块");
    finish();
}

#elif LESSON == 10
static void demo(void *unused)
{
    struct mm_struct *a = mm_alloc(), *b = mm_alloc();
    u64 va = 0x400000;
    u64 pa1 = __pa(get_free_page()), pa2 = __pa(get_free_page());

    map_page(a->pgd, va, pa1, PTE_W);
    map_page(b->pgd, va, pa2, PTE_W);
    mm_switch(a);
    strlcpy((char *)va, "我是 A", 32);
    mm_switch(b);
    strlcpy((char *)va, "我是 B", 32);

    mm_switch(a);
    printk("地址空间 A 的 0x%lx：%s\n", va, (char *)va);
    mm_switch(b);
    printk("地址空间 B 的 0x%lx：%s\n", va, (char *)va);
    printk("同一个虚拟地址，物理地址分别是 0x%lx 和 0x%lx\n", pa1, pa2);

    /* 按需分配：先只登记“这段地址归我”，碰到时才给内存 */
    vma_add(a, 0x800000, 0x900000, VM_WRITE);
    printk("登记了 256 页，实际映射：%s\n", walk(a->pgd, 0x800000, false) ? "有页表" : "还没有");
    printk("处理缺页返回 %d，", handle_mm_fault(a, 0x800123, true));
    printk("越界的地址返回 %d\n", handle_mm_fault(a, 0x900000, true));
    finish();
}

#elif LESSON == 11
static volatile bool stop;
static void spin(void *arg)
{
    while (!stop)                       /* 从不主动让出 CPU，全靠时钟打断 */
        ;
    printk("  %s：权重 %lu，用了 %lu 个时钟周期\n", current->comm, current->weight, current->ticks);
}
static void demo(void *unused)
{
    struct task_struct *a = kthread_run(spin, NULL, "worker-a");
    struct task_struct *b = kthread_run(spin, NULL, "worker-b");

    b->weight = 2048;
    printk("pid %d 和 pid %d 抢 CPU 2 秒，b 的权重是 a 的两倍\n", a->pid, b->pid);
    msleep(2000);
    stop = true;
    msleep(100);
    finish();
}

#elif LESSON == 12
#define N 200000
static volatile long counter;
static spinlock_t lock;
static struct wait_queue done = WAIT_QUEUE_INIT(done);
static volatile int finished;

static void add(void *use_lock)
{
    for (int i = 0; i < N; i++) {
        u64 flags = 0;
        if (use_lock)
            flags = spin_lock_irqsave(&lock);
        long v = counter;               /* 读 */
        for (volatile int d = 0; d < 20; d++)
            ;                           /* 故意拖一下，让问题容易出现 */
        counter = v + 1;                /* 写 */
        if (use_lock)
            spin_unlock_irqrestore(&lock, flags);
    }
    finished++;
    wake_up(&done);
}
static void demo(void *unused)
{
    for (long use_lock = 0; use_lock <= 1; use_lock++) {
        counter = finished = 0;
        kthread_run(add, (void *)use_lock, "add-1");
        kthread_run(add, (void *)use_lock, "add-2");
        wait_event(done, finished == 2);
        printk("%s：应该是 %d，实际 %ld%s\n", use_lock ? "加锁" : "不加锁",
               2 * N, counter, counter == 2 * N ? "" : "（丢了一些）");
    }
    finish();
}

#elif LESSON == 13
static void demo(void *unused)
{
    kthread_run((void (*)(void *))user_demo, NULL, "user");
    msleep(300);
    printk("用户程序结束，内核还活着\n");
    finish();
}

#elif LESSON == 14
static void demo(void *unused)
{
    char buf[128];
    int err = 0;
    struct file *f = file_open("/hello.txt", 0, &err);

    BUG_ON(!f);
    ssize_t n = vfs_read(f, buf, sizeof(buf) - 1);
    buf[n] = 0;
    printk("/hello.txt（%ld 字节）：%s", n, buf);
    file_put(f);

    f = file_open("/tmp/note", O_CREAT | O_RDWR, &err);
    BUG_ON(!f);
    vfs_write(f, "写进去的内容", 18);
    f->pos = 0;
    n = vfs_read(f, buf, sizeof(buf) - 1);
    buf[n] = 0;
    printk("/tmp/note：%s\n", buf);

    f = file_open("/dev/console", O_WRONLY, &err);
    BUG_ON(!f);
    const char *msg = "写 /dev/console 就是写屏幕\n";
    vfs_write(f, msg, strlen(msg));
    f = file_open("/nope", 0, &err);
    printk("打开不存在的文件：%s，错误码 %d\n", f ? "成功" : "失败", err);
    finish();
}
#endif
#endif /* LESSON < 15 */
