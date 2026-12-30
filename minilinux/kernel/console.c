/* 第 7 课：串口控制台。QEMU 会把串口的输出显示在终端里。 */
#include "kernel.h"

#define COM1 0x3f8

void console_init(void)
{
    outb(COM1 + 1, 0x00);       /* 先关掉串口中断 */
    outb(COM1 + 3, 0x80);       /* 打开“设置波特率”开关 */
    outb(COM1 + 0, 0x01);       /* 除数 1 → 115200 */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);       /* 8 个数据位，无校验，1 个停止位 */
    outb(COM1 + 2, 0xc7);       /* 打开缓冲 */
    outb(COM1 + 4, 0x0b);       /* 允许串口发出中断（第 16 课收键盘时用） */
}

void console_putc(char c)
{
    if (c == '\n')
        console_putc('\r');
    while (!(inb(COM1 + 5) & 0x20))     /* 状态寄存器第 5 位 = 可以发送了 */
        ;
    outb(COM1, c);
}

void console_write(const char *s, size_t n)
{
    while (n--)
        console_putc(*s++);
}
