/* 第 6 课小实验：512 字节的引导扇区。没有操作系统，直接在 BIOS 上运行。 */
    .code16                     /* 刚开机时 CPU 处于 16 位模式 */
    .globl _start
_start:
    xorw %ax, %ax
    movw %ax, %ds
    movw $msg, %si
1:  lodsb                       /* 从 si 指的地方取一个字节放进 al，si 加 1 */
    testb %al, %al
    jz 2f                       /* 遇到 0 就结束 */
    movb $0x0e, %ah             /* BIOS 的 0x10 号服务，功能 0x0e：显示一个字符 */
    int $0x10
    jmp 1b
2:  hlt
    jmp 2b

msg:
    .asciz "512 bytes is enough to boot!\r\n"

    .org 510                    /* 补 0，直到第 510 字节 */
    .word 0xaa55                /* BIOS 靠这两个字节认出引导扇区 */
