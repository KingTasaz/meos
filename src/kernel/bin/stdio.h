#ifndef STDIO_H
#define STDIO_H

#include "../ulib.h"


char numbers[] = "0123456789";
void print_num(int num)
{
    //if (numOutputIsColoured)
    //    tset_text_colour(col_blue);

    int rem;

    char buffer[10];
    int count = 0;

    if (num < 0) {
        putc('-');
        num = num * -1;
    }

    do {
        rem = num % 10;
        num = num / 10;
        buffer[count++] = numbers[rem];
    } while (num && count < 10);

    while (--count >= 0)
        putc(buffer[count]);

    //if (numOutputIsColoured)
    //    tset_text_colour(col_white);
}

static char hexdigits[] = "0123456789ABCDEF";
static void print_hex(uint64_t hex)
{
    //if (hexOutputIsColoured)
    //    tset_text_colour(col_yell);

    uint64_t rem;

    char buffer[16];
    int count = 0;

    putc('0');
    putc('x');

    do {
        rem = hex % 16;
        hex = hex / 16;
        buffer[count++] = hexdigits[rem];
    } while (hex && count < 16);

    while (--count >= 0)
        putc(buffer[count]);

    //if (hexOutputIsColoured)
    //    tset_text_colour(col_white);
}


static void printf(const char* __restrict__ format, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, format);

    for (const char* p = format; *p; p++)
    {
        if (*p != '%') {
            putc(*p);
            continue;
        }

        p++;

        if (!*p)
            break;

        switch (*p) {
            case 'd':   // int
                print_num(__builtin_va_arg(args, int));
                break;

            case 'x':   // hex
                print_hex(__builtin_va_arg(args, uint64_t));
                break;

            case 'c':   // char
                putc((char)__builtin_va_arg(args, int));
                break;

            case 's':   // string
                println(__builtin_va_arg(args, char* ));
                break;

            case '%':
                putc('%');
                break;
        }
    }

    __builtin_va_end(args);
}


#endif