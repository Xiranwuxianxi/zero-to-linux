/* 第 14 课：虚拟文件系统。上层只认 file / dentry / inode，具体怎么读写交给 fops。 */
#include "kernel.h"

struct dentry *root;
static u32 next_ino = 1;

struct inode *new_inode(u32 mode, const struct file_operations *fops)
{
    struct inode *i = kmalloc(sizeof(*i));

    if (i) {
        i->ino = next_ino++;
        i->mode = mode;
        i->fops = fops;
    }
    return i;
}

struct dentry *d_add(struct dentry *dir, const char *name, struct inode *inode)
{
    struct dentry *d = kmalloc(sizeof(*d));

    if (!d)
        return NULL;
    strlcpy(d->name, name, sizeof(d->name));
    d->inode = inode;
    d->parent = dir ? dir : d;              /* 根目录的上级是它自己 */
    INIT_LIST_HEAD(&d->children);
    INIT_LIST_HEAD(&d->sibling);
    if (dir)
        list_add_tail(&d->sibling, &dir->children);
    return d;
}

/* 从路径里取出下一段，例如 "/bin/ls" 先得到 "bin"，再得到 "ls" */
static const char *next_part(const char *p, char *name, size_t n)
{
    size_t len = 0;

    while (*p == '/')
        p++;
    if (!*p)
        return NULL;
    while (*p && *p != '/') {
        if (len < n - 1)
            name[len++] = *p;
        p++;
    }
    name[len] = 0;
    return p;
}

static struct dentry *find_child(struct dentry *dir, const char *name)
{
    struct dentry *d;

    if (!strcmp(name, "."))
        return dir;
    if (!strcmp(name, ".."))
        return dir->parent;
    list_for_each_entry(d, &dir->children, sibling)
        if (!strcmp(d->name, name))
            return d;
    return NULL;
}

/* 一段一段往下走。如果只差最后一段没找到，把上级目录和名字告诉调用者，方便新建。 */
static struct dentry *walk_path(const char *path, struct dentry **parent, char *last)
{
    struct dentry *d = path[0] == '/' || !current->cwd ? root : current->cwd;
    const char *p = path;

    if (parent)
        *parent = NULL;
    while ((p = next_part(p, last, sizeof(d->name)))) {
        if ((d->inode->mode & S_IFMT) != S_IFDIR)
            return NULL;
        struct dentry *next = find_child(d, last);
        if (!next) {
            while (*p == '/')
                p++;
            if (!*p && parent)
                *parent = d;
            return NULL;
        }
        d = next;
    }
    return d;
}

struct dentry *lookup(const char *path)
{
    char last[32];

    return walk_path(path, NULL, last);
}

struct dentry *create(const char *path, u32 mode, const struct file_operations *fops, int *err)
{
    struct dentry *dir;
    char name[32];

    if (walk_path(path, &dir, name)) {
        *err = -EEXIST;
        return NULL;
    }
    if (!dir) {
        *err = -ENOENT;
        return NULL;
    }
    struct inode *i = new_inode(mode, fops);
    struct dentry *d = i ? d_add(dir, name, i) : NULL;
    if (!d) {
        kfree(i);
        *err = -ENOMEM;
    }
    return d;
}

struct file *file_alloc(struct inode *inode, int flags)
{
    struct file *f = kmalloc(sizeof(*f));

    if (f) {
        f->refcount = 1;
        f->flags = flags;
        f->inode = inode;
        f->fops = inode ? inode->fops : NULL;
    }
    return f;
}

struct file *file_open(const char *path, int flags, int *err)
{
    struct dentry *d = lookup(path);

    if (!d && (flags & O_CREAT))
        d = create(path, S_IFREG | 0644, &ramfs_fops, err);
    else if (!d)
        *err = -ENOENT;
    if (!d)
        return NULL;
    if ((d->inode->mode & S_IFMT) == S_IFDIR && (flags & O_ACCMODE)) {
        *err = -EISDIR;
        return NULL;
    }
    if ((flags & O_TRUNC) && (d->inode->mode & S_IFMT) == S_IFREG)
        d->inode->size = 0;

    struct file *f = file_alloc(d->inode, flags);
    if (f)
        f->dentry = d;
    else
        *err = -ENOMEM;
    return f;
}

struct file *file_get(struct file *f)
{
    f->refcount++;
    return f;
}

void file_put(struct file *f)
{
    if (--f->refcount)
        return;                             /* fork 或 dup2 之后，还有别人在用 */
    if (f->fops && f->fops->release)
        f->fops->release(f);
    kfree(f);
}

/* 不管是普通文件、串口还是管道，都走这一个入口 */
ssize_t vfs_read(struct file *f, char *buf, size_t n)
{
    if ((f->flags & O_ACCMODE) == O_WRONLY)
        return -EBADF;
    if (!f->fops || !f->fops->read)
        return (f->inode && (f->inode->mode & S_IFMT) == S_IFDIR) ? -EISDIR : -EINVAL;
    return f->fops->read(f, buf, n);
}

ssize_t vfs_write(struct file *f, const char *buf, size_t n)
{
    if ((f->flags & O_ACCMODE) == 0)
        return -EBADF;
    if (!f->fops || !f->fops->write)
        return -EINVAL;
    return f->fops->write(f, buf, n);
}

int fd_install(struct file *f)
{
    for (int fd = 0; fd < NR_OPEN; fd++)    /* 总是用最小的空位 */
        if (!current->files[fd]) {
            current->files[fd] = f;
            return fd;
        }
    return -EMFILE;
}

/* ls 用的：把目录内容按 Linux 规定的格式排进 buf */
struct dirent64 { u64 ino; s64 off; u16 reclen; u8 type; char name[]; } __attribute__((packed));

ssize_t vfs_getdents(struct file *f, char *buf, size_t n)
{
    struct dentry *d;
    size_t used = 0, idx = 0;

    if (!f->dentry || (f->inode->mode & S_IFMT) != S_IFDIR)
        return -ENOTDIR;
    list_for_each_entry(d, &f->dentry->children, sibling) {
        size_t len = (offsetof(struct dirent64, name) + strlen(d->name) + 1 + 7) & ~7UL;

        if (idx++ < f->pos)
            continue;                       /* 上次已经给过的 */
        if (used + len > n)
            return used ? (ssize_t)used : -EINVAL;
        struct dirent64 *e = (struct dirent64 *)(buf + used);
        e->ino = d->inode->ino;
        e->off = idx;
        e->reclen = len;
        e->type = (d->inode->mode & S_IFMT) >> 12;
        strlcpy(e->name, d->name, strlen(d->name) + 1);
        used += len;
        f->pos = idx;
    }
    return used;
}

int dentry_path(struct dentry *d, char *buf, size_t n)
{
    char tmp[256];
    size_t pos = sizeof(tmp) - 1;

    tmp[pos] = 0;
    if (d == root)
        tmp[--pos] = '/';
    for (; d != root; d = d->parent) {      /* 从下往上走，所以从后往前填 */
        size_t len = strlen(d->name);
        if (len + 1 > pos)
            return -ENAMETOOLONG;
        pos -= len;
        memcpy(tmp + pos, d->name, len);
        tmp[--pos] = '/';
    }
    if (sizeof(tmp) - pos > n)
        return -EINVAL;
    memcpy(buf, tmp + pos, sizeof(tmp) - pos);
    return sizeof(tmp) - pos;
}

static ssize_t console_fwrite(struct file *f, const char *buf, size_t n)
{
    console_write(buf, n);
    return n;
}
static const struct file_operations console_fops = { .write = console_fwrite };

void vfs_init(void)
{
    int err;

    root = d_add(NULL, "", new_inode(S_IFDIR | 0755, NULL));
    current->cwd = root;
    unpack_initramfs();
    if (!lookup("/dev"))
        create("/dev", S_IFDIR | 0755, NULL, &err);
    if (!lookup("/proc"))
        create("/proc", S_IFDIR | 0755, NULL, &err);
    if (!lookup("/dev/console"))
        create("/dev/console", S_IFCHR | 0600, &console_fops, &err);
}
