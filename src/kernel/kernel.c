#include "kernel.h"
#include "types.h"
#include "keyboard.h"
#include "timer.h"
#include "memory.h"

// MARK: Data
uint64_t KERNEL_virtualBase;
uint64_t KERNEL_virtualAddr;

// Colours
byte col_white = 0x0F;
byte col_red = 0x04;
byte col_green = 0x0A;
byte col_blue = 0x09;
byte col_yell = 0x0E;
byte col_cyan = 0x0B;

bool_t hexOutputIsColoured = true;
bool_t numOutputIsColoured = true;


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
    if (numOutputIsColoured)
        set_text_colour(col_blue);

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

    if (numOutputIsColoured)
        set_text_colour(col_white);
}

char hexdigits[] = "0123456789ABCDEF";
void print_hex(uint64_t hex)
{
    if (hexOutputIsColoured)
        set_text_colour(col_yell);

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

    if (hexOutputIsColoured)
        set_text_colour(col_white);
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





// MARK: Failures
void VGA_KernelFaultEntry(void)
{
    hexOutputIsColoured = false;
    numOutputIsColoured = false;
    newline();
    newline();
    set_text_colour(col_red);
    printf("================ KERNEL PANIC ================\n");
    newline();
    printf("The kernel encountered an unrecoverable error.\n");
    newline();
}

void VGA_KernelFaultExit(void)
{
    newline();
    printf("==============================================\n");
}


static const char* const pagefault_errorcodes[] = {
    "Present",
    "Write",
    "User",
    "Reserved",
    "Fetch"
};
void faultHandler_pagefault(PageFaultFrame* frame)
{ 

    uint64_t cr2;
    asm volatile ("mov %%cr2, %0" : "=r"(cr2));

    VGA_KernelFaultEntry();
    
    printf("PAGE FAULT (#PF)\n");
    printf("Access violation at memory address %x\n", cr2);
    if (!frame->error_code) { printf("Did you attempt to free a null pointer?\n"); }
    newline();
    printf("RIP:                %x\n", frame->rip);

    printf("Error Code:         %x ( ", frame->error_code);
    if (frame->error_code & 0x01) { printf("%s ", pagefault_errorcodes[0]); }
    else { printf("!%s ", pagefault_errorcodes[0]); }
    if (frame->error_code & 0x02) { printf("%s ", pagefault_errorcodes[1]); }
    if (frame->error_code & 0x04) { printf("%s ", pagefault_errorcodes[2]); }
    if (frame->error_code & 0x08) { printf("%s ", pagefault_errorcodes[3]); }
    if (frame->error_code & 0x10) { printf("%s ", pagefault_errorcodes[4]); }
    printf(")\n");

    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}
void __forcefail_pagefault(void) { *(volatile uint64_t*)0xDEADBEEF = 123; }





// MARK: Kernel Entry
void kernel_main(MemoryMapEntry* memory_map, uint64_t memory_map_count, uint64_t kernel_size)
{
    set_text_colour(col_cyan);
    printf("===== MEOS is Loading =====\n");
    set_text_colour(col_white);

    memory_init(memory_map, memory_map_count, kernel_size);

    printf("Format Test 1\n");
    // printf("Format Test 2: %c\n", 'a');
    // printf("Format Test 3: %s %c\n", "string string 12", '3');
    // printf("Format Test 4: %d\n", 123);
    // printf("Format Test 5: %x\n", 0xDEADBEEFDEADBEEF);
    // printf("Format Test 6: %c %c %c\n", 'a', 'b', 'c');
    printf("Format Test 7: %s %c%c %s is %x%d\n", "hello", 'm', 'y', "name", 0xDA, 5);
    // printf("Formatting: 100%% working\n");

    printf("Ticks: %d\n", getticks());
    // delay(10);
    // printf("Ticks: %d\n", getticks());

    int x = 2;
    printf("X @ %x\n", &x);

    // Test Page Mapping
    map_page(0x40000000, alloc_page(), PAGE_WRITE);
    map_page(0x40001000, alloc_page(), PAGE_WRITE);
    map_page((KERNEL_virtualBase + 0x110000), alloc_page(), PAGE_WRITE);
    *(uint8_t*)0x40000000 = 0xAA;
    *(uint8_t*)0x40001000 = 0xBB;
    *(uint8_t*)(KERNEL_virtualBase + 0x110000) = 0xCC;
    printf("Expect 0xAA: %x\n", *(uint8_t*)0x40000000);
    printf("Expect 0xBB: %x\n", *(uint8_t*)0x40001000);
    printf("Expect 0xCC: %x\n", *(uint8_t*)(KERNEL_virtualBase + 0x110000));
    unmap_page(0x40000000);
    unmap_page(0x40001000);
    unmap_page((KERNEL_virtualBase + 0x110000));

    // Test kmalloc
    printf("Testing kmalloc...   ");
    void* a = kmalloc(1000);
    void* b = kmalloc(5000);
    void* c = kmalloc(2 * 1024 * 1024);
    *(uint32_t*)a = 123;
    *(uint32_t*)b = 456;
    *(uint32_t*)c = 789;
    printf("%d %d %d\n",
        *(uint32_t*)a,
        *(uint32_t*)b,
        *(uint32_t*)c);
    kfree(a);
    kfree(b);
    kfree(c);

    


    printf("\nBegin typing...\n>> ");
    while (1) {
        putc(getchar());
    }

    halt();
}
