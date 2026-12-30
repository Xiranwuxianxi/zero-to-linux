u64 buddy_of(u64 pfn, int order)
{
    return pfn ^ (1UL << order);
}

int size_to_order(u64 bytes)
{
    int order = 0;

    while ((4096UL << order) < bytes)
        order++;
    return order;
}

bool buddy_alloc(int free_blocks[11], int order)
{
    int o = order;

    while (o <= 10 && !free_blocks[o])
        o++;
    if (o > 10)
        return false;
    free_blocks[o]--;
    while (o > order)
        free_blocks[--o]++;
    return true;
}

void push_free(void **head, void *obj)
{
    *(void **)obj = *head;
    *head = obj;
}

void *pop_free(void **head)
{
    void *obj = *head;

    if (obj)
        *head = *(void **)obj;
    return obj;
}
