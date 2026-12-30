#include <elf.h>

int child_exit_code(int code)
{
    int status;
    pid_t pid = fork();

    if (pid == 0)
        _exit(code);
    waitpid(pid, &status, 0);
    return WEXITSTATUS(status);
}

int run_and_capture(char *const argv[], char *buf, int size)
{
    int fds[2], len = 0;
    ssize_t n;

    if (pipe(fds))
        return -1;
    pid_t pid = fork();
    if (pid == 0) {
        dup2(fds[1], 1);
        close(fds[0]);
        close(fds[1]);
        execve(argv[0], argv, (char *[]){ NULL });
        _exit(127);
    }
    close(fds[1]);              /* 不关的话，自己也算“还有人会写”，下面永远读不到结尾 */
    while (len < size - 1 && (n = read(fds[0], buf + len, size - 1 - len)) > 0)
        len += n;
    buf[len] = 0;
    close(fds[0]);
    waitpid(pid, NULL, 0);
    return len;
}

int count_load_segments(const void *data)
{
    const Elf64_Ehdr *h = data;
    const Elf64_Phdr *ph;
    int n = 0;

    if (memcmp(h->e_ident, "\177ELF", 4) || h->e_ident[4] != 2)
        return -1;
    ph = (const Elf64_Phdr *)((const char *)data + h->e_phoff);
    for (int i = 0; i < h->e_phnum; i++)
        n += ph[i].p_type == PT_LOAD;
    return n;
}
