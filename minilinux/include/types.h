#pragma once
/* 固定宽度的整数类型。u = 无符号，数字 = 占多少个二进制位。 */
typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long      u64;
typedef long               s64;
typedef u64                size_t;
typedef s64                ssize_t;
typedef _Bool              bool;

#define true  1
#define false 0
#define NULL  ((void *)0)

/* 成员 member 在结构体 type 里距离开头多少字节 */
#define offsetof(type, member) __builtin_offsetof(type, member)

/* 已知成员的地址，反推整个结构体的地址。第 4 课专门讲它。 */
#define container_of(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
