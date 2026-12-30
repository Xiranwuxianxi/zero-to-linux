/* 第 14 课：内存文件系统，以及 initramfs 的解包。 */
#include "kernel.h"

static ssize_t ramfs_read(struct file *f, char *buf, size_t n)
{
    struct inode *i = f->inode;

    if (f->pos >= i->size)
        return 0;                           /* 0 = 读到文件末尾了 */
    n = MIN(n, i->size - f->pos);
    memcpy(buf, i->data + f->pos, n);
    f->pos += n;
    return n;
}

static ssize_t ramfs_write(struct file *f, const char *buf, size_t n)
{
    struct inode *i = f->inode;

    if (f->flags & O_APPEND)
        f->pos = i->size;
    if (f->pos + n > i->capacity) {         /* 放不下：换一块更大的，搬过去 */
        size_t cap = MAX((f->pos + n) * 2, 64UL);
        u8 *bigger = kmalloc(cap);

        if (!bigger)
            return -ENOMEM;
        if (i->data)
            memcpy(bigger, i->data, i->size);
        kfree(i->data);
        i->data = bigger;
        i->capacity = cap;
    }
    if (f->pos > i->size)
        memset(i->data + i->size, 0, f->pos - i->size);
    memcpy(i->data + f->pos, buf, n);
    f->pos += n;
    i->size = MAX(i->size, f->pos);
    return n;
}

const struct file_operations ramfs_fops = { .read = ramfs_read, .write = ramfs_write };

/* ---------- initramfs：cpio 的 newc 格式 ---------- */
/* 每个文件 = 110 字节的头 + 文件名 + 内容，后两者都补齐到 4 的倍数。
 * 头里的数字全是 8 个十六进制字符。 */
static u32 hex8(const char *s)
{
    u32 v = 0;

    for (int i = 0; i < 8; i++) {
        char c = s[i];
        v = v << 4 | (c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
    }
    return v;
}

void unpack_initramfs(void)
{
    struct boot_module *m = __va(boot_info->modlist);
    int count = 0;

    if (!boot_info->nr_modules) {
        printk("没有 initramfs\n");
        return;
    }
    char *p = __va(m->addr), *end = p + m->size;

    while (p + 110 <= end && !memcmp(p, "070701", 6)) {
        u32 mode = hex8(p + 14), size = hex8(p + 54), namelen = hex8(p + 94);
        char *name = p + 110;
        char *data = p + ((110 + namelen + 3) & ~3U);
        int err = 0;

        if (!strcmp(name, "TRAILER!!!"))
            break;
        p = data + ((size + 3) & ~3U);
        if (!strcmp(name, "."))
            continue;

        bool dir = (mode & S_IFMT) == S_IFDIR;
        struct dentry *d = create(name, mode, dir ? NULL : &ramfs_fops, &err);
        if (!d) {
            printk("initramfs：跳过 %s（错误 %d）\n", name, err);
            continue;
        }
        if (size) {
            d->inode->data = kmalloc(size);
            BUG_ON(!d->inode->data);
            memcpy(d->inode->data, data, size);
            d->inode->size = d->inode->capacity = size;
        }
        count++;
    }
    printk("initramfs：解开 %d 个文件\n", count);

    /* 内容都搬走了，原来占的内存还给伙伴系统 */
    for (u64 pa = PAGE_ALIGN_DOWN(m->addr); pa < PAGE_ALIGN(m->addr + m->size); pa += PAGE_SIZE) {
        free_pages(phys_to_page(pa), 0);
        total_pages++;
    }
}
