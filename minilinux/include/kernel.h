#pragma once
/* 整个迷你内核共用的声明，按课程顺序排列。 */
#include "types.h"
#include "list.h"

/* ========== 第 6 课：启动 ========== */
#define KBASE       0xffffffff80000000UL    /* 内核代码所在的虚拟地址 */
#define PAGE_OFFSET 0xffff888000000000UL    /* 全部物理内存的直接映射，和 Linux 用同一个地址 */
#define __va(pa)    ((void *)((u64)(pa) + PAGE_OFFSET))         /* 物理 → 虚拟 */
#define __pa(va)    ((u64)(va) >= KBASE ? (u64)(va) - KBASE : (u64)(va) - PAGE_OFFSET)

/* QEMU 按 PVH 协议启动我们时，交过来的信息（结构由协议规定） */
struct boot_info {
    u32 magic, version, flags, nr_modules;
    u64 modlist, cmdline, rsdp, memmap;
    u32 memmap_entries, reserved;
};
struct boot_module { u64 addr, size, cmdline, reserved; };
struct boot_memmap { u64 addr, size; u32 type, reserved; };     /* type 1 = 可用内存 */
extern struct boot_info *boot_info;

/* 端口读写：CPU 和老式外设说话的方式 */
static inline void outb(u16 port, u8 v)  { asm volatile("outb %0, %1" : : "a"(v), "Nd"(port)); }
static inline void outw(u16 port, u16 v) { asm volatile("outw %0, %1" : : "a"(v), "Nd"(port)); }
static inline u8 inb(u16 port)
{
    u8 v;
    asm volatile("inb %1, %0" : "=a"(v) : "Nd"(port));
    return v;
}

/* ========== 第 7 课：打印 ========== */
void console_init(void);
void console_putc(char c);
void console_write(const char *s, size_t n);
int  printk(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int  snprintf(char *buf, size_t n, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
void panic(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
#define BUG_ON(cond) do { if (cond) panic("BUG: %s:%d: %s\n", __FILE__, __LINE__, #cond); } while (0)

void  *memset(void *d, int c, size_t n);
void  *memcpy(void *d, const void *s, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
void   strlcpy(char *d, const char *s, size_t n);

/* ========== 第 8 课：中断 ========== */
/* 进入内核时保存下来的全部寄存器。顺序必须和 trap_entry.S 压栈的顺序一致。 */
struct pt_regs {
    u64 r15, r14, r13, r12, bp, bx, r11, r10, r9, r8, ax, cx, dx, si, di;
    u64 vec;            /* 中断号 */
    u64 err;            /* 错误码；系统调用时存系统调用号 */
    u64 ip, cs, flags, sp, ss;      /* 这五个由 CPU 自动压栈 */
};
#define KERNEL_CS 0x10
#define KERNEL_DS 0x18
#define USER_DS   0x2b
#define USER_CS   0x33
#define user_mode(regs) (((regs)->cs & 3) == 3)
#define HZ 100                      /* 时钟每秒响 100 次 */

extern volatile u64 jiffies;        /* 开机以来时钟响了多少次 */
void trap_init(void);
void timer_init(void);
void request_irq(int irq, void (*handler)(struct pt_regs *));
void set_kernel_stack(u64 top);

static inline u64 local_irq_save(void)
{
    u64 flags;
    asm volatile("pushfq; popq %0; cli" : "=r"(flags) : : "memory");
    return flags;
}
static inline void local_irq_restore(u64 flags)
{
    asm volatile("pushq %0; popfq" : : "r"(flags) : "memory", "cc");
}
static inline void local_irq_enable(void)  { asm volatile("sti" : : : "memory"); }
static inline void local_irq_disable(void) { asm volatile("cli" : : : "memory"); }

/* ========== 第 9 课：物理内存 ========== */
#define PAGE_SHIFT 12
#define PAGE_SIZE  4096UL
#define PAGE_ALIGN(x)      (((u64)(x) + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1))
#define PAGE_ALIGN_DOWN(x) ((u64)(x) & ~(PAGE_SIZE - 1))
#define MAX_ORDER  10               /* 最大一块 = 2^10 页 = 4MB */

struct page {                       /* 每个物理页对应一个，记录这页的情况 */
    struct list_head list;
    int  refcount;                  /* 有几处在用这一页 */
    u8   order;                     /* 这一块有 2^order 页 */
    bool free;                      /* 是不是某个空闲块的第一页 */
    u16  slab_size;                 /* 被 slab 切成多大的小块，0 = 不归 slab 管 */
};
extern struct page *mem_map;
void  page_alloc_init(void);
struct page *alloc_pages(int order);
void  free_pages(struct page *p, int order);
void *get_free_page(void);          /* 要一页，内容清零，返回虚拟地址 */
void  put_page(struct page *p);     /* 引用减一，减到 0 就释放 */
u64   nr_free_pages(void);
extern u64 total_pages;
static inline u64 page_to_pfn(struct page *p)    { return p - mem_map; }
static inline void *page_address(struct page *p) { return __va(page_to_pfn(p) << PAGE_SHIFT); }
static inline struct page *virt_to_page(void *v) { return mem_map + (__pa(v) >> PAGE_SHIFT); }
static inline struct page *phys_to_page(u64 pa)  { return mem_map + (pa >> PAGE_SHIFT); }

void *kmalloc(size_t size);         /* 内容清零（相当于 Linux 的 kzalloc） */
void  kfree(void *p);

/* ========== 第 10 课：虚拟内存 ========== */
typedef u64 pte_t;
#define PTE_P   (1UL << 0)          /* 存在 */
#define PTE_W   (1UL << 1)          /* 可写 */
#define PTE_U   (1UL << 2)          /* 用户态可访问 */
#define PTE_NX  (1UL << 63)         /* 不可执行 */
#define PTE_ADDR(e) ((e) & 0x000ffffffffff000UL)
#define TASK_SIZE   0x00007ffffffff000UL    /* 用户态地址的上限 */

#define VM_WRITE 1
#define VM_EXEC  2
struct vma {                        /* 一段连续的、权限相同的用户地址 */
    u64 start, end;
    int flags;
    struct vma *next;
};
struct mm_struct {                  /* 一个进程的整个地址空间 */
    pte_t *pgd;
    struct vma *vmas;
    u64 brk_start, brk;
    int users;
};
void vm_init(void);
struct mm_struct *mm_alloc(void);
struct mm_struct *mm_copy(struct mm_struct *old);
void mm_put(struct mm_struct *mm);
void mm_switch(struct mm_struct *mm);
struct vma *vma_add(struct mm_struct *mm, u64 start, u64 end, int flags);
struct vma *vma_find(struct mm_struct *mm, u64 addr);
pte_t *walk(pte_t *pgd, u64 va, bool alloc);
int  map_page(pte_t *pgd, u64 va, u64 pa, u64 prot);
int  handle_mm_fault(struct mm_struct *mm, u64 addr, bool write);

/* ========== 第 11 课：进程与调度 ========== */
#define TASK_RUNNING       0
#define TASK_INTERRUPTIBLE 1
#define TASK_ZOMBIE        2
#define NR_OPEN 16
#define STACK_ORDER 1               /* 内核栈 2 页 = 8KB */

struct wait_queue { struct list_head head; };

struct task_struct {
    u64  ksp;                       /* 被切走时的内核栈位置。必须是第一个成员，switch.S 要用 */
    int  state;
    int  pid;
    char comm[16];
    void *stack;
    u64  weight;                    /* 权重越大，分到的 CPU 越多。普通 = 1024 */
    u64  vruntime;                  /* 虚拟运行时间，谁小谁先跑 */
    u64  wake_at;                   /* 睡到哪个时刻，0 = 没有定时 */
    u64  ticks;                     /* 实际用了多少个时钟周期 */
    struct list_head run_list;      /* 挂在就绪队列上 */
    struct list_head wait_list;     /* 挂在等待队列上 */
    struct list_head tasks;         /* 挂在全部进程的链表上 */
    struct task_struct *parent;
    struct wait_queue child_wait;
    int  exit_code;
    struct mm_struct *mm;           /* 内核线程没有用户地址空间，为 NULL */
    struct file *files[NR_OPEN];
    struct dentry *cwd;
};
extern struct task_struct *current;
extern struct list_head all_tasks;
extern volatile bool need_resched;
void sched_init(void);
void sched_tick(void);
void schedule(void);
void wake_up_process(struct task_struct *t);
struct task_struct *task_alloc(const char *name);
struct task_struct *kthread_run(void (*fn)(void *), void *arg, const char *name);
void do_exit(int code) __attribute__((noreturn));
void cpu_idle(void) __attribute__((noreturn));
void msleep(u64 ms);

/* ========== 第 12 课：同步 ========== */
typedef struct { volatile int locked; } spinlock_t;
u64  spin_lock_irqsave(spinlock_t *l);
void spin_unlock_irqrestore(spinlock_t *l, u64 flags);

#define WAIT_QUEUE_INIT(name) { LIST_HEAD_INIT((name).head) }
void init_waitqueue(struct wait_queue *q);
void sleep_on(struct wait_queue *q);        /* 必须在关中断时调用 */
void wake_up(struct wait_queue *q);
/* 睡到条件成立为止。醒来后要重新检查，所以是循环。 */
#define wait_event(q, cond) do {            \
        u64 __f = local_irq_save();         \
        while (!(cond))                     \
            sleep_on(&(q));                 \
        local_irq_restore(__f);             \
    } while (0)

struct mutex { bool locked; struct wait_queue wq; };
#define MUTEX_INIT(name) { false, WAIT_QUEUE_INIT((name).wq) }
void mutex_lock(struct mutex *m);
void mutex_unlock(struct mutex *m);

/* ========== 第 13 课：系统调用 ========== */
#define EPERM   1
#define ENOENT  2
#define EIO     5
#define ENOEXEC 8
#define EBADF   9
#define ECHILD  10
#define ENOMEM  12
#define EFAULT  14
#define EEXIST  17
#define ENOTDIR 20
#define EISDIR  21
#define EINVAL  22
#define EMFILE  24
#define EPIPE   32
#define ENAMETOOLONG 36
#define ENOSYS  38
void syscall_init(void);
void user_demo(void);
bool user_ok(const void *p, size_t n, bool write);  /* 用户传来的地址能不能用 */
int  copy_str_from_user(char *dst, const char *src, size_t n);
void return_to_user(struct pt_regs *regs) __attribute__((noreturn));

/* ========== 第 14 课：文件系统 ========== */
#define S_IFMT  0170000
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_IFCHR 0020000
#define S_IFIFO 0010000
#define O_ACCMODE 3
#define O_WRONLY  1
#define O_RDWR    2
#define O_CREAT   0100
#define O_TRUNC   01000
#define O_APPEND  02000

struct file;
struct file_operations {            /* “这种文件怎么读写”，一组函数指针 */
    ssize_t (*read)(struct file *f, char *buf, size_t n);
    ssize_t (*write)(struct file *f, const char *buf, size_t n);
    void    (*release)(struct file *f);
};
struct inode {                      /* 文件本身：类型、大小、内容 */
    u32 ino, mode;
    size_t size, capacity;
    u8 *data;
    const struct file_operations *fops;
    void *private;
};
struct dentry {                     /* 目录里的一个名字，指向 inode */
    char name[32];
    struct inode *inode;
    struct dentry *parent;
    struct list_head children, sibling;
};
struct file {                       /* 一次打开：读到哪了、用什么方式打开的 */
    int refcount, flags;
    size_t pos;
    struct dentry *dentry;
    struct inode *inode;
    const struct file_operations *fops;
    void *private;
};
extern struct dentry *root;
extern const struct file_operations ramfs_fops;
void vfs_init(void);
struct inode  *new_inode(u32 mode, const struct file_operations *fops);
struct dentry *d_add(struct dentry *dir, const char *name, struct inode *inode);
struct dentry *lookup(const char *path);
struct dentry *create(const char *path, u32 mode, const struct file_operations *fops, int *err);
struct file *file_alloc(struct inode *inode, int flags);
struct file *file_open(const char *path, int flags, int *err);
struct file *file_get(struct file *f);
void    file_put(struct file *f);
ssize_t vfs_read(struct file *f, char *buf, size_t n);
ssize_t vfs_write(struct file *f, const char *buf, size_t n);
int     fd_install(struct file *f);
ssize_t vfs_getdents(struct file *f, char *buf, size_t n);
int     dentry_path(struct dentry *d, char *buf, size_t n);
void    unpack_initramfs(void);

/* ========== 第 15 课：fork / exec / 管道 ========== */
int  do_fork(struct pt_regs *regs);
int  do_execve(struct pt_regs *regs, const char *path, char *const *argv, char *const *envp);
int  do_wait(int pid, int *status);
int  do_pipe(int *fds);
void run_init(void *unused);

/* ========== 第 16 课：驱动 ========== */
void drivers_init(void);
int  register_chrdev(const char *name, const struct file_operations *fops);
