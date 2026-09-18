// upt = user process test

#include "../ulib.h"

char* mystr = "Running in Ring 3!\n";

__attribute__((section(".text.start")))
void _start(char* args)
{
    while (*mystr)
        putc(*mystr++);

    exit(0);
}