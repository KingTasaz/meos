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

    printf("\nmail test:\n");
    msend((uint64_t)get_process(), 6, (uint8_t*)"Hello");
    char buffer[10];
    uint64_t size = 0;
    while (!size)
        size = mrecv((uint8_t*)buffer);
    buffer[size] = '\0';
    printf("recv: %s\n", buffer);

    printf("\nopening window...\n");
    graphics_interaction rq;
    rq.program = (uint64_t)get_process();
    rq.request = GRPHXRQ_CREATE_WINDOW;
    rq.data.create_window.width = 80;
    rq.data.create_window.height = 80;
    strcpy(rq.data.create_window.name, "UPT Window");
    msend(graphics, sizeof(rq), (uint8_t*)&rq);

    uint8_t mailbuffer[256];
    size = 0;
    while (!size)
        size = mrecv(mailbuffer);

    if (((graphics_interaction*)mailbuffer)->request == GRPHXRS_WINDOW_CREATED)
    {
        window_t handle;
        handle.id = ((graphics_interaction*)mailbuffer)->data.window_created.winData.id;
        handle.vbuffer = ((graphics_interaction*)mailbuffer)->data.window_created.winData.vbuffer;
        handle.size = ((graphics_interaction*)mailbuffer)->data.window_created.winData.size;
        fast_memset32(handle.vbuffer, 0xFFFF00FF, handle.size / 4);

        printf("Window creation successfull. Press 'c' to quit...\n");

        while (getchar() != 'c')
            asm volatile ("hlt");
    }

    while (*mystr2)
        putc(*mystr2++);

    exit(0);
}