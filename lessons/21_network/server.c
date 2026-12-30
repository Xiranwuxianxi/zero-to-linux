/* 第 21 课：最小的网页服务器 */
#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);            /* TCP */
    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port   = htons(80),                        /* 网络用大端，要转换 */
    };                                                  /* 地址为 0：接受任何来源 */
    int on = 1;

    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) || listen(s, 16))
        return 1;
    for (;;) {
        int c = accept(s, NULL, NULL);                  /* 等一个人连进来 */
        char req[1024];
        const char *resp = "HTTP/1.0 200 OK\r\n\r\nHello from my own server!\n";

        if (c < 0)
            continue;
        if (read(c, req, sizeof(req)) > 0)
            write(c, resp, strlen(resp));
        close(c);
    }
}
