/* 第 15 课：把 ELF 程序装进内存，换掉当前进程的内容。 */
#include "kernel.h"

struct elf_header {
    u8  ident[16];
    u16 type, machine;
    u32 version;
    u64 entry, phoff, shoff;
    u32 flags;
    u16 ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
};
struct program_header {
    u32 type, flags;
    u64 offset, vaddr, paddr, filesz, memsz, align;
};
#define PT_LOAD 1

#define STACK_TOP  0x7ffffffff000UL
#define STACK_SIZE (1UL << 20)              /* 1MB，用到多少给多少 */
#define MAX_ARGS   16
#define ARG_BYTES  1024

/* 把一段内容写进（还没启用的）地址空间，缺页就补 */
static int write_mm(struct mm_struct *mm, u64 va, const void *src, size_t n)
{
    while (n) {
        size_t off = va & (PAGE_SIZE - 1), len = MIN(n, PAGE_SIZE - off);
        pte_t *e = walk(mm->pgd, va, false);

        if (!e || !(*e & PTE_P)) {
            if (handle_mm_fault(mm, va, false))
                return -ENOMEM;
            e = walk(mm->pgd, va, false);
        }
        memcpy((char *)__va(PTE_ADDR(*e)) + off, src, len);
        va += len;
        src = (const char *)src + len;
        n -= len;
    }
    return 0;
}

static int load_elf(struct mm_struct *mm, struct inode *inode, u64 *entry)
{
    struct elf_header *h = (void *)inode->data;

    if (inode->size < sizeof(*h) || memcmp(h->ident, "\177ELF", 4) ||
        h->type != 2 || h->machine != 62)   /* 静态可执行文件，x86-64 */
        return -ENOEXEC;
    if (h->phoff + (u64)h->phnum * sizeof(struct program_header) > inode->size)
        return -ENOEXEC;

    struct program_header *ph = (void *)(inode->data + h->phoff);
    u64 end = 0;

    for (int i = 0; i < h->phnum; i++, ph++) {
        if (ph->type != PT_LOAD || !ph->memsz)
            continue;
        if (ph->vaddr >= TASK_SIZE - STACK_SIZE || ph->memsz > (64UL << 20) ||
            ph->filesz > ph->memsz || ph->offset + ph->filesz > inode->size)
            return -ENOEXEC;
        int flags = (ph->flags & 2 ? VM_WRITE : 0) | (ph->flags & 1 ? VM_EXEC : 0);

        if (!vma_add(mm, PAGE_ALIGN_DOWN(ph->vaddr), PAGE_ALIGN(ph->vaddr + ph->memsz), flags))
            return -ENOMEM;
        /* 文件里有的照抄；memsz 多出来的部分（未初始化变量）缺页时自然是 0 */
        if (write_mm(mm, ph->vaddr, inode->data + ph->offset, ph->filesz))
            return -ENOMEM;
        end = MAX(end, PAGE_ALIGN(ph->vaddr + ph->memsz));
    }
    mm->brk_start = mm->brk = end + PAGE_SIZE;      /* 堆从程序后面开始 */
    if (!vma_add(mm, mm->brk_start, mm->brk_start, VM_WRITE) ||
        !vma_add(mm, STACK_TOP - STACK_SIZE, STACK_TOP, VM_WRITE))
        return -ENOMEM;
    *entry = h->entry;
    return 0;
}

/* 把 argv/envp 从旧地址空间抄到内核。旧空间马上要拆了，必须先抄。 */
static int copy_args(char *const *uv, char *buf, size_t size, int *off, bool from_user)
{
    int n = 0;
    size_t used = 0;

    for (; uv && n < MAX_ARGS - 1; n++) {
        if (from_user && !user_ok(&uv[n], 8, false))
            return -EFAULT;
        if (!uv[n])
            break;
        off[n] = used;
        int len = from_user ? copy_str_from_user(buf + used, uv[n], size - used) : (int)strlen(uv[n]);
        if (len < 0)
            return len;
        if (!from_user)
            strlcpy(buf + used, uv[n], size - used);
        used += len + 1;
    }
    off[n] = used;
    return n;
}

int do_execve(struct pt_regs *regs, const char *path, char *const *argv, char *const *envp)
{
    int argo[MAX_ARGS], envo[MAX_ARGS], argc, envc, err;
    bool from_user = current->mm != NULL;
    char *args = kmalloc(ARG_BYTES), *envs = kmalloc(ARG_BYTES);
    struct mm_struct *mm = mm_alloc();
    struct dentry *d = lookup(path);
    u64 entry, sp = STACK_TOP;
    u64 vec[2 * MAX_ARGS + 4];
    int n = 0;

    err = !d ? -ENOENT : (d->inode->mode & S_IFMT) != S_IFREG ? -ENOEXEC : !mm || !args || !envs ? -ENOMEM : 0;
    if (err)
        goto fail;
    err = argc = copy_args(argv, args, ARG_BYTES, argo, from_user);
    if (err < 0)
        goto fail;
    err = envc = copy_args(envp, envs, ARG_BYTES, envo, from_user);
    if (err < 0)
        goto fail;
    err = load_elf(mm, d->inode, &entry);
    if (err)
        goto fail;

    /* 栈顶先放字符串，再往下放 argc、argv 指针、envp 指针。这是 Linux 规定的格式。 */
    sp -= envo[envc];
    u64 env_base = sp;
    sp -= argo[argc];
    u64 arg_base = sp;
    vec[n++] = argc;
    for (int i = 0; i < argc; i++)
        vec[n++] = arg_base + argo[i];
    vec[n++] = 0;
    for (int i = 0; i < envc; i++)
        vec[n++] = env_base + envo[i];
    vec[n++] = 0;
    vec[n++] = 0;                           /* 辅助信息，空 */
    vec[n++] = 0;
    sp = (sp - n * 8) & ~15UL;              /* 入口处 rsp 必须是 16 的倍数 */
    if (write_mm(mm, env_base, envs, envo[envc]) || write_mm(mm, arg_base, args, argo[argc]) ||
        write_mm(mm, sp, vec, n * 8)) {
        err = -ENOMEM;
        goto fail;
    }

    /* 从这里开始不能回头了：换上新的地址空间 */
    struct mm_struct *old = current->mm;
    current->mm = mm;
    mm_switch(mm);
    mm_put(old);
    strlcpy(current->comm, d->name, sizeof(current->comm));
    memset(regs, 0, sizeof(*regs));
    regs->ip = entry;
    regs->sp = sp;
    regs->cs = USER_CS;
    regs->ss = USER_DS;
    regs->flags = 0x202;
    err = 0;
    goto out;
fail:
    mm_put(mm);
out:
    kfree(args);
    kfree(envs);
    return err;
}

/* 1 号进程：从内核线程变成第一个用户程序 */
void run_init(void *unused)
{
    char *argv[] = { LESSON >= 16 ? "/init" : "/bin/forktest", NULL };
    char *envp[] = { "PATH=/bin", "HOME=/", NULL };
    int err = 0;

    current->cwd = root;
    for (int i = 0; i < 3; i++) {           /* 0 输入、1 输出、2 错误，都指向控制台 */
        struct file *f = file_open("/dev/console", O_RDWR, &err);
        BUG_ON(!f);
        fd_install(f);
    }
    struct pt_regs tmp;

    err = do_execve(&tmp, argv[0], argv, envp);
    if (err)
        panic("找不到能运行的 %s（错误 %d）", argv[0], err);
    printk("内存剩余 %lu/%lu 页，运行 %s\n", nr_free_pages(), total_pages, argv[0]);
    local_irq_disable();
    return_to_user(&tmp);
}
