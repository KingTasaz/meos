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
    printf("graphics dirver: %x\n\n\n", graphics);

    uint64_t numPrograms = get_number_programs();
    printf("Current Running Programs (%d):\n", numPrograms);
    for (uint64_t i = 0; i < numPrograms+1; i++)
    {
        program_info_t p;
        uint64_t ok = get_program_by_index(i, &p);
        if (!ok)
            continue;
        printf(" - %d   %s (%d)", p.id, p.name, p.priority);
        if (!p.alive)
            printf("( STOPPED )");
        putc('\n');
        //printf(" - %d   %s\n", i, (char*)p);
    }

    printf("\nmalloc() test:\n");
    void* a = malloc(1024);
    void* b = malloc(1024 * 10);
    printf("a: %x    b: %x\n", a, b);
    free(a);
    free(b);

    while (*mystr2)
        putc(*mystr2++);

    exit(0);
}