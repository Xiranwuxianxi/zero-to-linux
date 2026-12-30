/* 一个小 shell：命令、参数、管道 |、重定向 > >> <、后台 &、cd 和 exit。 */
#include "ulib.h"

#define MAX_ARGS 16

/* 启动一段命令（不含管道）。in/out 是它的输入输出，返回子进程编号。 */
static int spawn(char **argv, char *infile, char *outfile, int append, int in, int out, int unused)
{
    int pid = fork();

    if (pid != 0)
        return pid;

    /* 以下在子进程里：先接好输入输出，再换成目标程序 */
    if (unused >= 0)
        close(unused);
    if (infile && (in = open(infile, O_RDONLY, 0)) < 0) {
        dprintf(2, "sh: 打不开 %s\n", infile);
        exit(1);
    }
    if (outfile && (out = open(outfile, O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC), 0644)) < 0) {
        dprintf(2, "sh: 不能写 %s\n", outfile);
        exit(1);
    }
    if (in != 0) {
        dup2(in, 0);
        close(in);
    }
    if (out != 1) {
        dup2(out, 1);
        close(out);
    }
    char path[64] = "/bin/";
    char *name = argv[0];
    if (name[0] != '/' && name[0] != '.') {
        int n = 5;
        for (char *p = argv[0]; *p && n < 63; p++)
            path[n++] = *p;
        path[n] = 0;
        name = path;
    }
    execve(name, argv, environ);
    dprintf(2, "sh: 找不到命令 %s\n", argv[0]);
    exit(127);
}

static void run_line(char *line)
{
    char *argv[MAX_ARGS], *infile = NULL, *outfile = NULL;
    int argc = 0, in = 0, last = -1, background = 0, append = 0;
    char *p = line;

    for (;;) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '&') {
            background = 1;
            *p++ = 0;
            continue;
        }
        if (*p == '>' || *p == '<') {
            char op = *p;
            *p++ = 0;
            append = op == '>' && *p == '>';
            if (append)
                p++;
            while (*p == ' ')
                p++;
            if (op == '>')
                outfile = p;
            else
                infile = p;
            while (*p && *p != ' ' && *p != '|' && *p != '>' && *p != '<')
                p++;
            if (*p == ' ')
                *p++ = 0;
            continue;
        }
        if (*p == '|' || *p == 0) {         /* 一段命令结束 */
            int more = *p == '|', fds[2] = { -1, 1 };

            if (more)
                *p++ = 0;
            argv[argc] = NULL;
            if (argc == 0)
                break;
            if (!more && in == 0 && !strcmp(argv[0], "cd")) {   /* 必须在 shell 自己里面做 */
                if (chdir(argc > 1 ? argv[1] : "/") < 0)
                    dprintf(2, "cd: 进不去 %s\n", argv[1]);
                return;
            }
            if (!more && in == 0 && !strcmp(argv[0], "exit"))
                exit(argc > 1 ? atoi(argv[1]) : 0);

            if (more && pipe(fds) < 0)
                break;
            last = spawn(argv, infile, outfile, append, in, fds[1], fds[0]);
            if (in != 0)
                close(in);                  /* 自己不用的一端必须关，否则对方等不到结束 */
            if (more)
                close(fds[1]);
            in = more ? fds[0] : 0;
            argc = 0;
            infile = outfile = NULL;
            if (!more)
                break;
            continue;
        }
        if (argc < MAX_ARGS - 1)
            argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '|' && *p != '>' && *p != '<' && *p != '&')
            p++;
        if (*p == ' ' || *p == '\t')
            *p++ = 0;
    }
    if (in != 0)
        close(in);
    if (last > 0 && !background) {
        int pid, status = 0;
        while ((pid = waitpid(-1, &status)) > 0)
            if (pid == last)
                break;
        if (status & 0x7f)
            printf("程序异常结束（信号 %d）\n", status & 0x7f);
    }
}

int main(void)
{
    char line[256], cwd[128];

    for (;;) {
        if (getcwd(cwd, sizeof(cwd)) < 0)
            cwd[0] = '?', cwd[1] = 0;
        printf("%s $ ", cwd);
        if (readline(0, line, sizeof(line)) < 0)
            break;
        run_line(line);
    }
    printf("\n");
    return 0;
}
