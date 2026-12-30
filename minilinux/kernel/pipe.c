/* 第 15 课：管道。一块环形缓冲区，一头写一头读，满了等，空了也等。 */
#include "kernel.h"

#define PIPE_SIZE 2048

struct pipe {
    char buf[PIPE_SIZE - 64];
    size_t head, tail;                      /* 写了多少、读了多少，一直增加 */
    int readers, writers;
    struct wait_queue wq;
};
#define CAP sizeof(((struct pipe *)0)->buf)

static ssize_t pipe_read(struct file *f, char *buf, size_t n)
{
    struct pipe *p = f->private;
    size_t i = 0;

    wait_event(p->wq, p->head != p->tail || !p->writers);
    while (i < n && p->tail != p->head)
        buf[i++] = p->buf[p->tail++ % CAP];
    wake_up(&p->wq);
    return i;                               /* 写的一方都关了，就返回 0，表示结束 */
}

static ssize_t pipe_write(struct file *f, const char *buf, size_t n)
{
    struct pipe *p = f->private;

    for (size_t i = 0; i < n; ) {
        wait_event(p->wq, p->head - p->tail < CAP || !p->readers);
        if (!p->readers)
            return -EPIPE;
        while (i < n && p->head - p->tail < CAP)
            p->buf[p->head++ % CAP] = buf[i++];
        wake_up(&p->wq);
    }
    return n;
}

static void pipe_release(struct file *f)
{
    struct pipe *p = f->private;

    if ((f->flags & O_ACCMODE) == O_WRONLY)
        p->writers--;
    else
        p->readers--;
    wake_up(&p->wq);
    if (!p->readers && !p->writers)
        kfree(p);
}

static const struct file_operations pipe_fops = {
    .read = pipe_read, .write = pipe_write, .release = pipe_release,
};

int do_pipe(int *fds)
{
    struct pipe *p = kmalloc(sizeof(*p));
    struct file *r = file_alloc(NULL, 0), *w = file_alloc(NULL, O_WRONLY);

    if (!p || !r || !w) {
        kfree(p), kfree(r), kfree(w);
        return -ENOMEM;
    }
    init_waitqueue(&p->wq);
    p->readers = p->writers = 1;
    r->private = w->private = p;
    r->fops = w->fops = &pipe_fops;

    int a = fd_install(r), b = a < 0 ? a : fd_install(w);
    if (b < 0) {
        if (a >= 0)
            current->files[a] = NULL;
        file_put(r);
        file_put(w);
        return -EMFILE;
    }
    fds[0] = a;
    fds[1] = b;
    return 0;
}
