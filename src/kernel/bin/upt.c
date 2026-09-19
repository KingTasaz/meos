// upt = user process test

#include "../ulib.h"

char* mystr = "UPT Entry\n";
char* mystr2 = "UPT Exit\n";

__attribute__((section(".text.start")))
void _start(char* args)
{
    while (*mystr)
        putc(*mystr++);

    tdelay(1000);

    while (*mystr2)
        putc(*mystr2++);

    exit(0);
}