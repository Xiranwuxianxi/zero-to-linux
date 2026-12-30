#include "check.h"
#include PRACTICE

static void check_child_exit_code(void)
{
    EXPECT(child_exit_code(0), 0);
    EXPECT(child_exit_code(42), 42);
}
static void check_run_and_capture(void)
{
    char b[64];
    EXPECT(run_and_capture((char *[]){ "/bin/echo", "hi", "there", NULL }, b, sizeof(b)), 9);
    EXPECT_STR(b, "hi there\n");
    EXPECT(run_and_capture((char *[]){ "/no/such/file", NULL }, b, sizeof(b)), 0);
}
static void check_count_load_segments(void)
{
    static _Alignas(8) char f[256];
    Elf64_Ehdr *h = (void *)f;
    Elf64_Phdr *p = (void *)(f + 64);
    EXPECT(count_load_segments("not an elf file.................................................."), -1);
    memcpy(h->e_ident, "\177ELF\2", 5);
    h->e_phoff = 64;
    h->e_phnum = 3;
    p[0].p_type = PT_LOAD;
    p[1].p_type = PT_NOTE;
    p[2].p_type = PT_LOAD;
    EXPECT(count_load_segments(f), 2);
}
int main(void)
{
    CHECK(child_exit_code);
    CHECK(run_and_capture);
    CHECK(count_load_segments);
    return checks_failed;
}
