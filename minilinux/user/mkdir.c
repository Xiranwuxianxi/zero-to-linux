#include "ulib.h"
int main(int argc, char **argv)
{
    if (argc < 2 || mkdir(argv[1], 0755) < 0) {
        dprintf(2, "mkdir: 失败\n");
        return 1;
    }
    return 0;
}
