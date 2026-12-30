/* 第 6 课：内核的第一段代码。
 * QEMU 把我们放进内存后跳到 pvh_start，此时 CPU 处于 32 位保护模式，没有分页。
 * 目标：建好最初的页表，进入 64 位模式，然后调用 C 函数 kmain。 */

/* 告诉 QEMU：我支持 PVH 启动协议，入口在 pvh_start（Linux 也有同样的一条说明） */
    .section .note.pvh, "a", @note
    .align 4
    .long 4                     /* 名字长度，"Xen" 加结尾的 0 */
    .long 8                     /* 内容长度 */
    .long 18                    /* 类型 18 = 32 位物理入口地址 */
    .asciz "Xen"
    .quad pvh_start

    .section .boot, "awx"
    .code32                     /* 以下按 32 位指令编译 */
    .globl pvh_start
pvh_start:
    cld
    movl %ebx, %edi             /* ebx = boot_info 的物理地址，留到最后当第一个参数 */

    /* 1. 填页表。三个虚拟地址范围都指向同一块物理内存（开头 1GB）：
     *    低地址            → 打开分页那一刻，还在用低地址执行，必须保留
     *    PAGE_OFFSET 直接映射 → 内核访问任意物理内存
     *    KBASE             → 内核代码自己 */
    movl $(boot_pdpt_low + 3),  boot_pml4               /* 第 0 项；3 = 存在 + 可写 */
    movl $(boot_pdpt_low + 3),  boot_pml4 + 273*8       /* 0xffff888000000000 对应第 273 项 */
    movl $(boot_pdpt_high + 3), boot_pml4 + 511*8       /* 0xffffffff80000000 对应第 511 项 */
    movl $(boot_pd + 3), boot_pdpt_low
    movl $(boot_pd + 3), boot_pdpt_high + 510*8

    movl $boot_pd, %edx
    movl $0x83, %eax            /* 0x80 = 这一项直接管 2MB 的大页 */
1:  movl %eax, (%edx)
    addl $8, %edx
    addl $0x200000, %eax
    cmpl $(boot_pd + 4096), %edx
    jne 1b                      /* 512 项 × 2MB = 1GB */

    /* 2. 四步打开 64 位模式 */
    movl %cr4, %eax
    orl  $(1 << 5), %eax        /* PAE：64 位分页的前提 */
    movl %eax, %cr4

    movl $boot_pml4, %eax
    movl %eax, %cr3             /* cr3 = 顶级页表的物理地址 */

    movl $0xC0000080, %ecx      /* EFER 寄存器的编号 */
    rdmsr
    orl  $0x901, %eax           /* 允许 syscall 指令 + 64 位模式 + 不可执行位 */
    wrmsr

    movl %cr0, %eax
    orl  $0x80010001, %eax      /* 打开分页；内核也遵守只读标记；保护模式 */
    movl %eax, %cr0

    /* 3. 换上 64 位的代码段，长跳转后正式进入 64 位 */
    lgdt boot_gdt_ptr
    ljmp $0x10, $start64

    .code64
start64:
    movl $0x18, %eax
    movl %eax, %ds
    movl %eax, %es
    movl %eax, %ss
    movq $boot_stack_top, %rsp  /* C 函数需要栈 */
    xorl %ebp, %ebp
    movq $kmain, %rax
    call *%rax                  /* 用绝对地址跳到高处的 kmain，第一个参数在 rdi */
2:  hlt
    jmp 2b

    .align 8
boot_gdt:
    .quad 0, 0
    .quad 0x00af9a000000ffff    /* 0x10：64 位代码段 */
    .quad 0x00cf92000000ffff    /* 0x18：数据段 */
boot_gdt_ptr:
    .word . - boot_gdt - 1
    .long boot_gdt

    .align 4096
    .globl boot_pml4
boot_pml4:      .fill 4096, 1, 0
boot_pdpt_low:  .fill 4096, 1, 0
boot_pdpt_high: .fill 4096, 1, 0
boot_pd:        .fill 4096, 1, 0

    .bss
    .align 16
    .globl boot_stack
boot_stack: .skip 16384
boot_stack_top:
