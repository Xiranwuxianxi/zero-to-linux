/* 第 13 课：系统调用。编号和参数顺序都和 x86-64 的 Linux 一样，
 * 所以 user/ 里的程序不用改，也能在真正的 Linux 上运行。 */
#include "kernel.h"

static void wrmsr(u32 msr, u64 v)
{
    asm volatile("wrmsr" : : "c"(msr), "a"((u32)v), "d"((u32)(v >> 32)));
}

extern void syscall_entry(void);

void syscall_init(void)
{
    /* STAR：进内核时用的段（0x10），回用户态时用的段的起点（0x23） */
    wrmsr(0xC0000081, 0x23UL << 48 | 0x10UL << 32);
    wrmsr(0xC0000082, (u64)syscall_entry);  /* LSTAR：syscall 跳到哪里 */
    wrmsr(0xC0000084, 0x47700);             /* SFMASK：进来时自动清掉的标志，包括中断开关 */
}

/* 用户给的指针不能信：整段都必须在用户空间里，并且是登记过的 */
bool user_ok(const void *p, size_t n, bool write)
{
    u64 addr = (u64)p, end = addr + n;

    if (end < addr || end > TASK_SIZE || !current->mm)
        return false;
    while (addr < end) {
        struct vma *v = vma_find(current->mm, addr);
        if (!v || (write && !(v->flags & VM_WRITE)))
            return false;
        addr = v->end;
    }
    return true;
}

int copy_str_from_user(char *dst, const char *src, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (!user_ok(src + i, 1, false))
            return -EFAULT;
        dst[i] = src[i];
        if (!dst[i])
            return i;
    }
    return -ENAMETOOLONG;
}

/* 每个系统调用都收到同样的 6 个参数，用几个取几个 */
#define ARGS u64 a0, u64 a1, u64 a2, u64 a3, u64 a4, struct pt_regs *regs

static s64 sys_getpid(ARGS) { return current->pid; }
static s64 sys_exit(ARGS)   { do_exit((a0 & 0xff) << 8); }
static s64 sys_yield(ARGS)  { schedule(); return 0; }

static s64 sys_nanosleep(ARGS)
{
    const u64 *ts = (const u64 *)a0;        /* { 秒, 纳秒 } */

    if (!user_ok(ts, 16, false))
        return -EFAULT;
    msleep(ts[0] * 1000 + ts[1] / 1000000);
    return 0;
}

static s64 sys_brk(ARGS)
{
    struct mm_struct *mm = current->mm;

    if (a0 >= mm->brk_start && a0 < mm->brk_start + (64UL << 20))
        for (struct vma *v = mm->vmas; v; v = v->next)
            if (v->start == mm->brk_start && v->end >= v->start) {
                v->end = MAX(v->end, PAGE_ALIGN(a0));   /* 只登记，用到时才给内存 */
                mm->brk = a0;
                break;
            }
    return mm->brk;
}

static s64 sys_reboot(ARGS)
{
    if (a2 != 0x4321fedc)
        return -EINVAL;
    printk("关机\n");
    outw(0x604, 0x2000);
    return 0;
}

#if LESSON < 14
static s64 sys_write(ARGS)
{
    if (!user_ok((void *)a1, a2, false))
        return -EFAULT;
    console_write((const char *)a1, a2);
    return a2;
}
#else
static struct file *fd_get(u64 fd)
{
    return fd < NR_OPEN ? current->files[fd] : NULL;
}

static s64 sys_read(ARGS)
{
    struct file *f = fd_get(a0);

    if (!f)
        return -EBADF;
    if (!user_ok((void *)a1, a2, true))
        return -EFAULT;
    return vfs_read(f, (char *)a1, a2);
}

static s64 sys_write(ARGS)
{
    struct file *f = fd_get(a0);

    if (!f)
        return -EBADF;
    if (!user_ok((void *)a1, a2, false))
        return -EFAULT;
    return vfs_write(f, (const char *)a1, a2);
}

static s64 sys_open(ARGS)
{
    char path[128];
    int err = copy_str_from_user(path, (char *)a0, sizeof(path));

    if (err < 0)
        return err;
    struct file *f = file_open(path, a1, &err);
    if (!f)
        return err;
    int fd = fd_install(f);
    if (fd < 0)
        file_put(f);
    return fd;
}

static s64 sys_close(ARGS)
{
    struct file *f = fd_get(a0);

    if (!f)
        return -EBADF;
    current->files[a0] = NULL;
    file_put(f);
    return 0;
}

static s64 sys_dup2(ARGS)
{
    struct file *f = fd_get(a0);

    if (!f || a1 >= NR_OPEN)
        return -EBADF;
    if (a0 != a1) {
        if (current->files[a1])
            file_put(current->files[a1]);
        current->files[a1] = file_get(f);
    }
    return a1;
}

static s64 sys_getdents64(ARGS)
{
    struct file *f = fd_get(a0);

    if (!f)
        return -EBADF;
    if (!user_ok((void *)a1, a2, true))
        return -EFAULT;
    return vfs_getdents(f, (char *)a1, a2);
}

static s64 sys_mkdir(ARGS)
{
    char path[128];
    int err = copy_str_from_user(path, (char *)a0, sizeof(path));

    if (err < 0)
        return err;
    return create(path, S_IFDIR | 0755, NULL, &err) ? 0 : err;
}

static s64 sys_chdir(ARGS)
{
    char path[128];
    int err = copy_str_from_user(path, (char *)a0, sizeof(path));

    if (err < 0)
        return err;
    struct dentry *d = lookup(path);
    if (!d)
        return -ENOENT;
    if ((d->inode->mode & S_IFMT) != S_IFDIR)
        return -ENOTDIR;
    current->cwd = d;
    return 0;
}

static s64 sys_getcwd(ARGS)
{
    if (!user_ok((void *)a0, a1, true))
        return -EFAULT;
    return dentry_path(current->cwd, (char *)a0, a1);
}

static s64 sys_uname(ARGS)
{
    static const char *const v[6] = { "MiniLinux", "mini", "0.16", "从零造一个 Linux", "x86_64", "" };

    if (!user_ok((void *)a0, 65 * 6, true))
        return -EFAULT;
    for (int i = 0; i < 6; i++)
        strlcpy((char *)a0 + i * 65, v[i], 65);
    return 0;
}
#endif

#if LESSON >= 15
static s64 sys_fork(ARGS) { return do_fork(regs); }

static s64 sys_execve(ARGS)
{
    char path[128];
    int err = copy_str_from_user(path, (char *)a0, sizeof(path));

    return err < 0 ? err : do_execve(regs, path, (char **)a1, (char **)a2);
}

static s64 sys_wait4(ARGS)
{
    int status = 0;

    if (a1 && !user_ok((void *)a1, 4, true))
        return -EFAULT;
    int pid = do_wait(a0, &status);
    if (pid > 0 && a1)
        *(int *)a1 = status;
    return pid;
}

static s64 sys_pipe(ARGS)
{
    return user_ok((void *)a0, 8, true) ? do_pipe((int *)a0) : -EFAULT;
}
#endif

/* 编号 → 函数。编号来自 Linux 的 syscall_64.tbl */
static s64 (*const syscall_table[])(ARGS) = {
    [1]   = sys_write,
    [12]  = sys_brk,
    [24]  = sys_yield,
    [35]  = sys_nanosleep,
    [39]  = sys_getpid,
    [60]  = sys_exit,
    [169] = sys_reboot,
#if LESSON >= 14
    [0]   = sys_read,
    [2]   = sys_open,
    [3]   = sys_close,
    [33]  = sys_dup2,
    [63]  = sys_uname,
    [79]  = sys_getcwd,
    [80]  = sys_chdir,
    [83]  = sys_mkdir,
    [217] = sys_getdents64,
#endif
#if LESSON >= 15
    [22]  = sys_pipe,
    [57]  = sys_fork,
    [59]  = sys_execve,
    [61]  = sys_wait4,
#endif
};

/* 由 syscall_entry.S 调用。返回值写进 regs->ax，用户程序就能在 rax 里拿到。 */
void do_syscall(struct pt_regs *regs)
{
    u64 nr = regs->err;

    if (nr < ARRAY_SIZE(syscall_table) && syscall_table[nr])
        regs->ax = syscall_table[nr](regs->di, regs->si, regs->dx, regs->r10, regs->r8, regs);
    else
        regs->ax = -ENOSYS;
    if (need_resched)
        schedule();
}

#if LESSON == 13
extern char demo_code[], demo_code_end[];

/* 造一个最小的用户地址空间：一页代码、一页栈，然后跳进去 */
void user_demo(void)
{
    struct mm_struct *mm = mm_alloc();
    void *code = get_free_page();

    memcpy(code, demo_code, demo_code_end - demo_code);
    vma_add(mm, 0x400000, 0x401000, VM_EXEC);
    vma_add(mm, 0x7ff000, 0x800000, VM_WRITE);
    map_page(mm->pgd, 0x400000, __pa(code), PTE_U);
    current->mm = mm;
    mm_switch(mm);

    struct pt_regs regs = {
        .ip = 0x400000, .cs = USER_CS, .flags = 0x202,      /* 0x200 = 允许中断 */
        .sp = 0x800000, .ss = USER_DS,
    };
    printk("准备进入用户态，pid=%d\n", current->pid);
    local_irq_disable();
    return_to_user(&regs);
}
#endif
