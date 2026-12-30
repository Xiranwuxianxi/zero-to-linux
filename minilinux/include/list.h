#pragma once
/* 双向循环链表，写法和 Linux 的 include/linux/list.h 相同。
 * 链表节点嵌在结构体里面，所以一套代码能串起任何类型的结构体。 */
#include "types.h"

struct list_head {
    struct list_head *next, *prev;
};

#define LIST_HEAD_INIT(name) { &(name), &(name) }
#define LIST_HEAD(name) struct list_head name = LIST_HEAD_INIT(name)

static inline void INIT_LIST_HEAD(struct list_head *h) { h->next = h->prev = h; }
static inline bool list_empty(const struct list_head *h) { return h->next == h; }

static inline void __list_add(struct list_head *n, struct list_head *prev, struct list_head *next)
{
    next->prev = n;
    n->next = next;
    n->prev = prev;
    prev->next = n;
}
static inline void list_add(struct list_head *n, struct list_head *h)      { __list_add(n, h, h->next); }
static inline void list_add_tail(struct list_head *n, struct list_head *h) { __list_add(n, h->prev, h); }

static inline void list_del(struct list_head *n)
{
    n->next->prev = n->prev;
    n->prev->next = n->next;
    n->next = n->prev = n;
}

#define list_entry(ptr, type, member) container_of(ptr, type, member)
#define list_first_entry(h, type, member) list_entry((h)->next, type, member)

/* 遍历：pos 依次指向每个结构体 */
#define list_for_each_entry(pos, h, member)                             \
    for (pos = list_entry((h)->next, __typeof__(*pos), member);         \
         &pos->member != (h);                                           \
         pos = list_entry(pos->member.next, __typeof__(*pos), member))

/* 遍历时允许删除当前节点：提前把下一个存在 n 里 */
#define list_for_each_entry_safe(pos, n, h, member)                     \
    for (pos = list_entry((h)->next, __typeof__(*pos), member),         \
         n = list_entry(pos->member.next, __typeof__(*pos), member);    \
         &pos->member != (h);                                           \
         pos = n, n = list_entry(n->member.next, __typeof__(*n), member))
