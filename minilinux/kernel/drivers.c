/* 第 16 课：驱动。键盘输入（串口中断）、/dev 下的设备、/proc 下的信息。 */
#include "kernel.h"

int register_chrdev(const char *name, const struct file_operations *fops)
{
    char path[48];
    int err = 0;
    struct dentry *d;

    snprintf(path, sizeof(path), "/dev/%s", name);
    d = lookup(path);
    if (d) {                                /* 已经有同名文件，换掉它的操作函数 */
        d->inode->fops = fops;
        d->inode->mode = S_IFCHR | 0666;
        return 0;
    }
    return create(path, S_IFCHR | 0666, fops, &err) ? 0 : err;
}

/* ---------- 控制台：上半部收字符，读的一方睡着等一整行 ---------- */
#define COM1 0x3f8
#define TTY_BUF 256
static struct {
    char buf[TTY_BUF];
    size_t head, tail, edit;    /* tail..head 可以读；head..edit 正在输入，还能退格 */
    bool eof;
    struct wait_queue wq;
} tty = { .wq = WAIT_QUEUE_INIT(tty.wq) };

static void tty_input(char c)
{
    if (c == '\r')
        c = '\n';
    if (c == 0x7f || c == '\b') {                       /* 退格 */
        if (tty.edit != tty.head) {
            /* 一个汉字占 3 个字节，后面的字节都以二进制 10 开头，要一起删 */
            while (tty.edit - tty.head > 1 && (tty.buf[(tty.edit - 1) % TTY_BUF] & 0xc0) == 0x80)
                tty.edit--;
            tty.edit--;
            console_write("\b \b", 3);
        }
        return;
    }
    if (c == 4) {                                       /* Ctrl-D */
        if (tty.edit == tty.head)
            tty.eof = true;
        tty.head = tty.edit;
        wake_up(&tty.wq);
        return;
    }
    if (tty.edit - tty.tail >= TTY_BUF - (c != '\n'))   /* 满了，留一格给回车 */
        return;
    tty.buf[tty.edit++ % TTY_BUF] = c;
    console_putc(c);                                    /* 回显 */
    if (c == '\n') {
        tty.head = tty.edit;                            /* 一整行可以交出去了 */
        wake_up(&tty.wq);
    }
}

static void serial_irq(struct pt_regs *regs)
{
    while (inb(COM1 + 5) & 1)                           /* 还有没读的字符 */
        tty_input(inb(COM1));
}

static ssize_t tty_read(struct file *f, char *buf, size_t n)
{
    size_t i = 0;

    wait_event(tty.wq, tty.head != tty.tail || tty.eof);
    u64 flags = local_irq_save();
    tty.eof = false;
    while (i < n && tty.tail != tty.head) {
        buf[i] = tty.buf[tty.tail++ % TTY_BUF];
        if (buf[i++] == '\n')
            break;
    }
    local_irq_restore(flags);
    return i;
}
static ssize_t tty_write(struct file *f, const char *buf, size_t n)
{
    console_write(buf, n);
    return n;
}
static const struct file_operations tty_fops = { .read = tty_read, .write = tty_write };

/* ---------- /dev/null 和 /dev/zero ---------- */
static ssize_t null_read(struct file *f, char *buf, size_t n)        { return 0; }
static ssize_t null_write(struct file *f, const char *buf, size_t n) { return n; }
static ssize_t zero_read(struct file *f, char *buf, size_t n)        { memset(buf, 0, n); return n; }
static const struct file_operations null_fops = { .read = null_read, .write = null_write };
static const struct file_operations zero_fops = { .read = zero_read, .write = null_write };

/* ---------- /proc：内容在读的那一刻现场生成 ---------- */
static int show_meminfo(char *buf, size_t n)
{
    return snprintf(buf, n, "MemTotal: %8lu kB\nMemFree:  %8lu kB\n", total_pages * 4, nr_free_pages() * 4);
}
static int show_uptime(char *buf, size_t n)
{
    return snprintf(buf, n, "%lu.%02lu\n", jiffies / HZ, jiffies % HZ);
}
static int show_tasks(char *buf, size_t n)
{
    static const char *const states[] = { "R", "S", "Z" };
    struct task_struct *t;
    size_t len = snprintf(buf, n, "  PID  PPID S  TICKS NAME\n");

    list_for_each_entry(t, &all_tasks, tasks)
        if (len < n)
            len += snprintf(buf + len, n - len, "%5d %5d %s %6lu %s\n", t->pid,
                            t->parent ? t->parent->pid : 0, states[t->state], t->ticks, t->comm);
    return MIN(len, n - 1);
}

static ssize_t proc_read(struct file *f, char *buf, size_t n)
{
    int (*show)(char *, size_t) = f->inode->private;
    char *page = get_free_page();

    if (!page)
        return -ENOMEM;
    size_t len = show(page, PAGE_SIZE);
    n = f->pos >= len ? 0 : MIN(n, len - f->pos);
    memcpy(buf, page + f->pos, n);
    f->pos += n;
    put_page(virt_to_page(page));
    return n;
}
static const struct file_operations proc_fops = { .read = proc_read };

static void proc_create(const char *path, int (*show)(char *, size_t))
{
    int err;
    struct dentry *d = create(path, S_IFREG | 0444, &proc_fops, &err);

    if (d)
        d->inode->private = show;
}

void drivers_init(void)
{
    register_chrdev("console", &tty_fops);
    register_chrdev("null", &null_fops);
    register_chrdev("zero", &zero_fops);
    proc_create("/proc/meminfo", show_meminfo);
    proc_create("/proc/uptime", show_uptime);
    proc_create("/proc/tasks", show_tasks);
    request_irq(4, serial_irq);
    outb(COM1 + 1, 1);                      /* 有字符到达就发中断 */
}
