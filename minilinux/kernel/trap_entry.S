/* 第 8 课：中断和异常的汇编入口。第 13 课的系统调用也从 trap_return 返回。 */

/* 把通用寄存器全部压栈，顺序和 struct pt_regs 倒过来（栈向低地址增长） */
    .macro PUSH_REGS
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
    .endm

    .text
    .globl trap_common
trap_common:
    PUSH_REGS
    cld
    movq %rsp, %rdi             /* 第一个参数 = 指向 pt_regs 的指针 */
    call trap_handler

    .globl trap_return
trap_return:                    /* 恢复现场，回到被打断的地方 */
    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %rbp
    popq %rbx
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rax
    popq %rcx
    popq %rdx
    popq %rsi
    popq %rdi
    addq $16, %rsp              /* 跳过 vec 和 err */
    iretq                       /* 弹出 ip cs flags sp ss，跳回去 */

/* void return_to_user(struct pt_regs *regs)：照着 regs 进入用户态 */
    .globl return_to_user
return_to_user:
    movq %rdi, %rsp
    jmp trap_return

/* 256 个入口，每个占 16 字节。只做两件事：补齐错误码、记下中断号。
 * 有些异常 CPU 会自动压错误码，其余的由我们压一个 0，保证栈的形状一致。 */
    .align 16
    .globl trap_stubs
trap_stubs:
    vec = 0
    .rept 256
    .align 16
    .if !(vec == 8 || (vec >= 10 && vec <= 14) || vec == 17 || vec == 21 || vec == 29 || vec == 30)
    pushq $0
    .endif
    pushq $vec
    jmp trap_common
    vec = vec + 1
    .endr
