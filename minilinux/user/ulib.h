#pragma once
/* 自己写的超小 C 库：把系统调用包装成函数，再加几个常用工具。 */
typedef unsigned long size_t;
typedef long ssize_t;
#define NULL ((void *)0)

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  0100
#define O_TRUNC  01000
#define O_APPEND 02000

ssize_t read(int fd, void *buf, size_t n);
ssize_t write(int fd, const void *buf, size_t n);
int  open(const char *path, int flags, int mode);
int  close(int fd);
int  pipe(int fds[2]);
int  dup2(int from, int to);
int  getpid(void);
int  fork(void);
int  execve(const char *path, char *const argv[], char *const envp[]);
void exit(int code) __attribute__((noreturn));
int  waitpid(int pid, int *status);
int  chdir(const char *path);
int  getcwd(char *buf, size_t n);
int  mkdir(const char *path, int mode);
int  uname(void *buf);
int  sleep_ms(long ms);
int  power_off(void);
ssize_t getdents64(int fd, void *buf, size_t n);
void *sbrk(long n);

extern char **environ;
size_t strlen(const char *s);
int  strcmp(const char *a, const char *b);
int  atoi(const char *s);
void printf(const char *fmt, ...);          /* 支持 %d %s %c %x %% */
void dprintf(int fd, const char *fmt, ...);
int  readline(int fd, char *buf, int n);    /* 读一行，去掉换行；到末尾返回 -1 */
