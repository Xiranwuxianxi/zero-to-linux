/* 第 11 课：void switch_to(struct task_struct *prev, struct task_struct *next)
 * 只需要保存“被调用者负责保存”的 6 个寄存器，其余的编译器已经在调用前处理好了。 */
    .text
    .globl switch_to
switch_to:
    pushq %rbp
    pushq %rbx
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    movq %rsp, (%rdi)           /* prev->ksp = 现在的栈 */
    movq (%rsi), %rsp           /* 换到 next 的栈，从这一行起就是另一个进程了 */
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %rbx
    popq %rbp
    ret                         /* 返回地址也是从 next 的栈上取的 */

/* 新内核线程第一次运行时从这里开始：rbx = 函数，r12 = 参数 */
    .globl kthread_start
kthread_start:
    movq %r12, %rdi
    sti
    call *%rbx
    xorl %edi, %edi
    call do_exit
