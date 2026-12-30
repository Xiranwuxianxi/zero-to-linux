/* 链接脚本：决定内核的每一部分放在内存的什么位置。
 * 两种地址要分清：
 *   物理地址：内存条上的真实位置，加载时用（1MB 开始）
 *   虚拟地址：打开分页后 CPU 使用的地址（KBASE + 物理地址）
 */
OUTPUT_FORMAT(elf64-x86-64)
ENTRY(pvh_start)

KBASE = 0xffffffff80000000;

PHDRS {
    boot PT_LOAD FLAGS(7);
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
    note PT_NOTE FLAGS(4);
}

SECTIONS {
    . = 1M;
    .boot : { *(.boot) } :boot              /* 分页打开之前运行，虚拟地址 = 物理地址 */
    .note.pvh : { *(.note.pvh) } :boot :note

    . = ALIGN(4096);
    . += KBASE;                             /* 从这里开始，虚拟地址搬到高处 */
    .text   : AT(ADDR(.text) - KBASE)   { *(.text .text.*) } :text
    .rodata : AT(ADDR(.rodata) - KBASE) { *(.rodata .rodata.*) } :text
    . = ALIGN(4096);
    .data   : AT(ADDR(.data) - KBASE)   { *(.data .data.*) } :data
    .bss    : AT(ADDR(.bss) - KBASE)    { *(.bss .bss.*) *(COMMON) } :data
    . = ALIGN(4096);
    _kernel_end = .;

    /DISCARD/ : { *(.comment) *(.eh_frame) *(.note.GNU-stack) *(.note.gnu.*) }
}
