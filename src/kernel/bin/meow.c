#include "../kapi.h"

int _start(kernel_api_t* api, char* args)
{
    //return 0;
    api->putc('M');
    api->putc('e');
    api->putc('o');
    api->putc('w');
    api->putc('\n');
    return 0;
}