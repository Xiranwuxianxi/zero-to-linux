/* 第 13 课：syscall 指令的入口。
 * CPU 执行 syscall 时只做三件事：返回地址放进 rcx，标志放进 r11，跳到这里。
 * 它不换栈，所以第一步必须自己换。 */
    .text
    .globl syscall_entry
syscall_entry:
    movq %rsp, user_rsp(%rip)       /* 先记住用户的栈 */
    movq kernel_rsp(%rip), %rsp     /* 换成当前进程的内核栈 */

    /* 手工拼出和中断一样的 pt_regs，这样两条路可以共用出口 */
    pushq $0x2b                     /* ss */
    pushq user_rsp(%rip)            /* sp */
    pushq %r11                      /* flags */
    pushq $0x33                     /* cs */
    pushq %rcx                      /* ip */
    pushq %rax                      /* err 的位置：存系统调用号 */
    pushq $0x80                     /* vec */
    pushq %rdi
    pushq %rsi
    pushq %rdx
    pushq %rcx
    pushq %rax
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %rbx
    pushq %rbp
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    cld
    movq %rsp, %rdi
    call do_syscall
    jmp trap_return

    .bss
    .align 8
user_rsp: .skip 8

/* 第 13 课演示用的用户程序，会被复制到用户地址去执行 */
    .section .rodata
    .globl demo_code, demo_code_end
demo_code:
    movl $1, %eax                   /* 1 = write */
    movl $1, %edi                   /* 文件描述符 1 = 标准输出 */
    leaq msg(%rip), %rsi
    movl $(msg_end - msg), %edx
    syscall
    movl $39, %eax                  /* 39 = getpid */
    syscall
    cli                             /* 特权指令，用户态没资格执行，会被内核结束 */
msg:
    .ascii "你好，我在用户态\n"
msg_end:
demo_code_end:
