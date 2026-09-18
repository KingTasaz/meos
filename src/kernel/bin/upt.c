// upt = user process test

#include "../ulib.h"

__attribute__((section(".text.start")))
void _start(char* args)
{
    //return;
    putc('a');
    exit(1);
}