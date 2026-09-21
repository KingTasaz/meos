// upt = user process test

#include "../ulib.h"
#include "stdio.h"

char* mystr = "UPT Entry\n";
char* mystr2 = "UPT Exit\n";

__attribute__((section(".text.start")))
void _start(char* args)
{
    while (*mystr)
        putc(*mystr++);

    uint64_t graphics = get_driver("graphics");
    printf("graphics dirver: %x\n", graphics);

    while (*mystr2)
        putc(*mystr2++);

    exit(0);
}