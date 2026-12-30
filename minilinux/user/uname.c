#include "ulib.h"
int main(void)
{
    static char u[6][65];       /* 内核名、主机名、版本号、版本说明、机器类型 */
    if (uname(u) < 0)
        return 1;
    printf("%s %s %s\n", u[0], u[2], u[4]);
    return 0;
}
