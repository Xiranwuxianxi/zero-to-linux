#include "ulib.h"
int main(int argc, char **argv)
{
    return argc > 1 ? sleep_ms(atoi(argv[1]) * 1000L) : 1;
}
