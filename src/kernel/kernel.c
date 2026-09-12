#include "kernel.h"

void print_num(int num);
void print_hex(unsigned int hex);
void println(const char* string);

// MARK: Kernel
void kernel_main(void)
{
    print("Hello from C!\n", 14);

    printf("Format Test 1\n");
    printf("Format Test 2: %c\n", 'a');
    printf("Format Test 3: %s %c\n", "string string 12", '3');
    printf("Format Test 4: %d\n", 123);
    printf("Format Test 5: %x\n", 0xDEADBEEF);

    halt();
}


void halt(void)
{
    while (1) {
        asm volatile ("hlt");
    }
}



// MARK: Printf
char numbers[] = "0123456789";
void print_num(int num)
{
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
}

char hexdigits[] = "0123456789ABCDEF";
void print_hex(unsigned int hex)
{
    int rem;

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
}

void println(const char* string)
{
    for (const char* p = string; *p; p++)
        putc(*p);
}


void printf(const char* __restrict__ format, ...)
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
                print_hex(__builtin_va_arg(args, unsigned int));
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