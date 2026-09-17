#include "../kapi.h"

int _start(kernel_api_t* api, char* args)
{
    //return 0;
    api->putc('M');
    api->putc('e');
    api->putc('o');
    api->putc('w');
    api->putc('\n');
    api->printf("Format Test %d %x %c %s\n", 157, 0xFFAA, 'p', "M30W");
    return 0;
}