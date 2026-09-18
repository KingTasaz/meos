#include "../ulib.h"

char* mystr = "Meow\n";

__attribute__((section(".text.start")))
void _start(char* args)
{
    while (*mystr)
        putc(*mystr++);

    char c = getchar();
    putc(c);

    exit(0);
}