#include "kernel.h"
#include "types.h"
#include "keyboard.h"
#include "scheduler.h"
#include "memory.h"
#include "disk.h"
#include "embedded.h"
#include "terminal.h"
#include "graphics.h"
#include "mouse.h"

// MARK: Data
uint64_t KERNEL_virtualBase;
uint64_t KERNEL_virtualAddr;

// Colours
uint32_t col_white = 0xFFFFFF;
uint32_t col_red = 0xFF0000;
uint32_t col_green = 0x00FF00;
uint32_t col_blue = 0x8888FF;
uint32_t col_yell = 0xFFFF00;
uint32_t col_cyan = 0x00FFFF;

bool_t hexOutputIsColoured = true;
bool_t numOutputIsColoured = true;

bool_t isPanic = false;

tss_t* TSS = 0;

typedef struct driver_t {
    char name[32];
    program_t* program;
} driver_t;

driver_t driverTable[256];
uint64_t driverCount = 256;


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
        tset_text_colour(col_blue);

    int rem;

    char buffer[10];
    int count = 0;

    if (num < 0) {
        tputc('-');
        num = num * -1;
    }

    do {
        rem = num % 10;
        num = num / 10;
        buffer[count++] = numbers[rem];
    } while (num && count < 10);

    while (--count >= 0)
        tputc(buffer[count]);

    if (numOutputIsColoured)
        tset_text_colour(col_white);
}
void dprint_num(int num)
{
    int rem;

    char buffer[10];
    int count = 0;

    if (num < 0) {
        debug_putc('-');
        num = num * -1;
    }

    do {
        rem = num % 10;
        num = num / 10;
        buffer[count++] = numbers[rem];
    } while (num && count < 10);

    while (--count >= 0)
        debug_putc(buffer[count]);
}


char hexdigits[] = "0123456789ABCDEF";
void print_hex(uint64_t hex)
{
    if (hexOutputIsColoured)
        tset_text_colour(col_yell);

    uint64_t rem;

    char buffer[16];
    int count = 0;

    tputc('0');
    tputc('x');

    do {
        rem = hex % 16;
        hex = hex / 16;
        buffer[count++] = hexdigits[rem];
    } while (hex && count < 16);

    while (--count >= 0)
        tputc(buffer[count]);

    if (hexOutputIsColoured)
        tset_text_colour(col_white);
}
void dprint_hex(uint64_t hex)
{
    uint64_t rem;

    char buffer[16];
    int count = 0;

    debug_putc('0');
    debug_putc('x');

    do {
        rem = hex % 16;
        hex = hex / 16;
        buffer[count++] = hexdigits[rem];
    } while (hex && count < 16);

    while (--count >= 0)
        debug_putc(buffer[count]);
}

void println(const char* string)
{
    for (const char* p = string; *p; p++)
        tputc(*p);
}
void dprintln(const char* string)
{
    for (const char* p = string; *p; p++)
        debug_putc(*p);
}


void printf(const char* __restrict__ format, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, format);

    for (const char* p = format; *p; p++)
    {
        if (*p != '%') {
            tputc(*p);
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
                tputc((char)__builtin_va_arg(args, int));
                break;

            case 's':   // string
                println(__builtin_va_arg(args, char* ));
                break;

            case '%':
                tputc('%');
                break;
        }
    }

    __builtin_va_end(args);
}
void dprintf(const char* __restrict__ format, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, format);

    for (const char* p = format; *p; p++)
    {
        if (*p != '%') {
            debug_putc(*p);
            continue;
        }

        p++;

        if (!*p)
            break;

        switch (*p) {
            case 'd':   // int
                dprint_num(__builtin_va_arg(args, int));
                break;

            case 'x':   // hex
                dprint_hex(__builtin_va_arg(args, uint64_t));
                break;

            case 'c':   // char
                debug_putc((char)__builtin_va_arg(args, int));
                break;

            case 's':   // string
                dprintln(__builtin_va_arg(args, char* ));
                break;

            case '%':
                debug_putc('%');
                break;
        }
    }

    __builtin_va_end(args);
}


void debug_putc(char c) { outb((uint8_t)c, 0xE9); }
void debug_print(const char* s) { while (*s) debug_putc(*s++); }
void debug_hex(uint64_t hex) {
    uint64_t rem;

    char buffer[16];
    int count = 0;

    debug_putc('0');
    debug_putc('x');

    do {
        rem = hex % 16;
        hex = hex / 16;
        buffer[count++] = hexdigits[rem];
    } while (hex && count < 16);

    while (--count >= 0)
        debug_putc(buffer[count]);
}




// MARK: Failures
bool_t faultHandled = true;

void VGA_KernelFaultEntry(void)
{
    asm volatile ("cli");

    set_current_screen(0);

    isPanic = true;

    debug_putc('\n');
    debug_print("PANIC!\n");

    if (!faultHandled)
    {
        tnewline();
        tnewline();
        printf("During the handling of that error, another error occured:\n");
        tnewline();
        tnewline();
        return;
    }


    faultHandled = false;

    hexOutputIsColoured = false;
    numOutputIsColoured = false;
    tnewline();
    tnewline();
    tset_text_colour(col_red);
    printf("================ KERNEL PANIC ================\n");
    tnewline();
    printf("The kernel encountered an unrecoverable error.\n");
    tnewline();
}

void VGA_KernelFaultExit(void)
{
    tnewline();
    printf("==============================================\n");

    faultHandled = true;
    draw_screen_framebuffer();
    halt();
}


void faultHandler_divideError(PageFaultFrame* frame)        // 0x00 (0)
{
    VGA_KernelFaultEntry();

    printf("DIVIDE ERROR (#DE)\n");
    printf("Attempted to perform an illegal division operation\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}
void __forcefail_diverror(void) { volatile uint64_t x = 0x00; uint64_t y = 0xFF / x; }


void faultHandler_debug(PageFaultFrame* frame)        // 0x01 (1)
{
    VGA_KernelFaultEntry();

    printf("DEBUG EXCEPTION (#DB)\n");
    printf("If you managed to trigger this then please tell me how\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_nmi(PageFaultFrame* frame)        // 0x02 (2)
{
    VGA_KernelFaultEntry();

    printf("NMI (NMI)\n");
    printf("Nonmaskable External Interrupt\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_breakpoint(PageFaultFrame* frame)        // 0x03 (3)
{
    VGA_KernelFaultEntry();

    printf("BREAKPOINT (#BP)\n");
    printf("int3\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}
void __forcefail_breakpoint(void) { asm volatile ("int3"); }

void faultHandler_overflow(PageFaultFrame* frame)        // 0x04 (4)
{
    VGA_KernelFaultEntry();

    printf("OVERFLOW (#OF)\n");
    printf("into\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_bound(PageFaultFrame* frame)        // 0x05 (5)
{
    VGA_KernelFaultEntry();

    printf("BOUND RANGE EXCEEDED (#BR)\n");
    printf("bound\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_opcode(PageFaultFrame* frame)        // 0x06 (6)
{
    VGA_KernelFaultEntry();

    printf("OPCODE (#UD)\n");
    printf("Attempted to call Undefined or Reserved opcode\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_nomath(PageFaultFrame* frame)        // 0x07 (7)
{
    VGA_KernelFaultEntry();

    printf("DEVICE NOT AVAILABLE (#NM)\n");
    printf("No math Coprocessor (lowkey just quit atp)\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_doublefault(PageFaultFrame* frame)        // 0x08 (8)
{
    VGA_KernelFaultEntry();

    printf("DOUBLE FAULT (#DF)\n");
    printf("Unable to handle fault\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_overrun(PageFaultFrame* frame)        // 0x09 (9)
{
    VGA_KernelFaultEntry();

    printf("SEGMENT OVERRUN ()\n");
    printf("Coprocessor Segment Overrun (via floating point instructions)\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:       **%x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_tss(PageFaultFrame* frame)        // 0x0A (10)
{
    VGA_KernelFaultEntry();

    printf("INVALID TSS (#TS)\n");
    printf("Invalid Task Switch or TSS Access\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:         %x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_noseg(PageFaultFrame* frame)        // 0x0B (11)
{
    VGA_KernelFaultEntry();

    printf("SEGMENT NOT PRESENT (#NP)\n");
    printf("Segment not present while accessing segment registers/systems\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:         %x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_stackseg(PageFaultFrame* frame)        // 0x0C (12)
{
    VGA_KernelFaultEntry();

    printf("STACK SEGMENT (#SS)\n");
    printf("Segment Fault during Stack Operation\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:         %x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}

void faultHandler_general(PageFaultFrame* frame)        // 0x0D (13)
{
    VGA_KernelFaultEntry();

    printf("GENERAL PROTECTION FAULT (#DB)\n");
    printf("Illegal memory operations coming to your location!\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:         %x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}


static const char* const pagefault_errorcodes[] = {
    "Present",
    "Write",
    "User",
    "Reserved",
    "Fetch"
};
void faultHandler_pagefault(PageFaultFrame* frame)      // 0x0E (14)
{ 
    //halt();

    uint64_t cr2;
    asm volatile ("mov %%cr2, %0" : "=r"(cr2));

    VGA_KernelFaultEntry();
    
    printf("PAGE FAULT (#PF)\n");
    printf("Access violation at memory address %x\n", cr2);
    if (!frame->error_code) { printf("Did you attempt to use a null pointer?\n"); }
    tnewline();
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

// 0x0F is intel reserved

void faultHandler_unhandledfault(PageFaultFrame* frame)
{
    VGA_KernelFaultEntry();

    printf("UNHANDLED FAULT (#XX)\n");
    printf("An error that I thought would never happen actually happened\n");
    printf("This fault was not accounted for so good\n");
    printf("luck figuring out what caused it  ;)\n");

    tnewline();
    printf("RIP:                %x\n", frame->rip);
    printf("Error Code:         %x\n", frame->error_code);
    printf("CS:                 %x\n", frame->cs);
    printf("RFLAGS:             %x\n", frame->rflags);

    VGA_KernelFaultExit();
}


void userfaultHandler_basic(void)
{
    VGA_KernelFaultEntry();
    
    printf("User Fault\n");

    VGA_KernelFaultExit();
}


static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t lo, hi;
    asm volatile ("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}

static inline void wrmsr(uint32_t msr, uint64_t val) {
    uint32_t lo = (uint32_t)val;
    uint32_t hi = (uint32_t)(val >> 32);
    asm volatile ("wrmsr" :: "a"(lo), "d"(hi), "c"(msr));
}

void setup_write_combining(void)
{
    uint64_t pat = rdmsr(IA32_PAT_MSR);
    pat &= ~(0xFFULL << (4 * 8));   // clear PAT slot 4
    pat |= (0x01ULL << (4 * 8));    // slot 4 = Write-Combining (encoding 0x01)
    wrmsr(IA32_PAT_MSR, pat);
}


// MARK: Kernel Entry
void kernel_main(MemoryMapEntry* memory_map, uint64_t memory_map_count, uint64_t kernel_size, graphics_info_t* graphics_info)
{
    debug_putc('k');
    memory_init(memory_map, memory_map_count, kernel_size);
    debug_putc('1');
    setup_write_combining();
    debug_putc('2');
    graphics_init(graphics_info);
    debug_putc('3');

    set_text_colour(col_cyan);
    printf("===== MEOS is Loading =====\n");
    set_text_colour(col_white);

    
    draw_screen_framebuffer();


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
    *(uint8_t*)0x40000000 = 0xAA;
    *(uint8_t*)0x40001000 = 0xBB;
    printf("Expect 0xAA: %x\n", *(uint8_t*)0x40000000);
    printf("Expect 0xBB: %x\n", *(uint8_t*)0x40001000);
    unmap_page(0x40000000);
    unmap_page(0x40001000);

    // Test kmalloc
    printf("Testing kmalloc...   ");
    void* a = kmalloc(1000);
    void* b = kmalloc(5000);
    *(uint32_t*)a = 123;
    *(uint32_t*)b = 456;
    printf("%d %d\n",
        *(uint32_t*)a,
        *(uint32_t*)b
    );
    kfree(a);
    kfree(b);

    
    draw_screen_framebuffer();

    
    uint64_t total_disk_space = disk_size();
    uint64_t tds_kb = total_disk_space / 1024;
    uint64_t tds_mb = total_disk_space / 1024 / 1024;
    printf("Disk Space: %d Bytes (=%d KiB) (=%d MiB) (=%d sectors)\n", total_disk_space, tds_kb, tds_mb, total_disk_space / 512);

    if (!total_disk_space) {
        set_text_colour(col_red);
        printf("Disk Failure.\n");
        halt();
    }

    disk_init();

    uint64_t test_sector = alloc_sector();
    printf("test sector: %d\n", test_sector);
    free_sector(test_sector);

    
    draw_screen_framebuffer();

    //printf("Press any key to continue...\n");
    //kgetchar();

    // Get GDT and TSS
    printf("a: %d, GDT: %x, TSS: +%x\n", gdt_info.a, gdt_info.GDTaddr, gdt_info.TSSoffset);
    uint64_t* gdt = (uint64_t*)gdt_info.GDTaddr;
    printf("%x %x\n", gdt[0], gdt[1]);

    uint8_t* desc = (uint8_t *)gdt_info.GDTaddr + gdt_info.TSSoffset;

    printf("Tss description at: %x\n", desc);

    /*
    >> 0:  0x12345678abcdefgh
    >> 16: 0x000012345678abcd
    >> 24: 0x00000012345678ab
    >> 32: 0x0000000012345678

    (+0)  xxxx     (4B 16b) 
    (+4)  efgh     (4)
    (+8)  cd       (2B  8b)
    (+10) xx       (2)
    (+12) 0x       (2)
    (+14) ab       (2)
    (+16) 12345678 (8B 32b)
    (+24) 0        (8)
    */

    uint64_t addr = 0;
    addr |= (uint64_t)*(uint16_t *)(desc + 2);  // base 15:0
    addr |= (uint64_t)*(uint8_t  *)(desc + 4) << 16; // base 23:16
    addr |= (uint64_t)*(uint8_t  *)(desc + 7) << 24; // base 31:24
    addr |= (uint64_t)*(uint32_t *)(desc + 8) << 32; // base 63:32
    TSS = (tss_t*)(addr);
    
    printf("A %x\n", TSS);

    // Set TSS Stack
    void* kstack = kmalloc(4096);
    TSS->RSP0 = (uint64_t)kstack + 4096;

    //halt();
    printf("\nKernel Boot Completed\n");
    debug_putc('{');

    scheduler_init();
    debug_putc('{');

    inode_t* upt = get_file(NULL, "/bin/upt");
    debug_putc('{');

    debug_putc('R');


    memstat_t pac;
    memstat(&pac);
    debug_putc('\n');
    debug_print("Mem Total: ");
    debug_hex(pac.total);
    debug_putc('\n');
    debug_print("Mem Used: ");
    debug_hex(pac.used);
    debug_putc('\n');
    debug_print("Mem Reserved: ");
    debug_hex(pac.reserved);

    tputc('a');
    debug_putc('{');
    
    draw_screen_framebuffer();
    debug_putc('{');

    // Start Drivers
    debug_print("starting mouse");
    mouse_init(graphics_info->width, graphics_info->height);
    debug_putc('{');

    inode_t* graphics_file = get_file(NULL, "drv/feline.msd");
    register_driver("graphics", graphics_file, CAP_FRAMEBUFFER);

    terminal_init();

    halt();
}


// MARK: String
bool_t strncmp(const char* a, const char* b, uint64_t max)
{
    uint64_t p = 0;
    while (p < max && a[p] && b[p]) {
        if (a[p] != b[p])
            return 1;
        p++;
    }

    // if one string ended before the other then theyre not equal
    if (p < max && (a[p] || b[p]))
        return 1;

    return 0;
}


void strncpy(char* dst, char* src, uint64_t max)
{
    uint64_t p = 0;
    while (p < max - 1 && src[p]) {
        dst[p] = src[p];
        p++;
    }
    dst[p] = '\0';
}

void strncpyb(char* dst, char* src, char**srcout, uint64_t max, char break_char)
{
    uint64_t p = 0;
    while (p < max - 1 && src[p] && src[p] != break_char) {
        dst[p] = src[p];
        p++;
    }
    if (srcout)
        *srcout = src + p;
    dst[p] = '\0';
}


// MARK: Drivers
program_t* get_driver(char* name)
{
    for (uint64_t i = 0; i < driverCount; i++)
    {
        if (!strncmp(name, driverTable[i].name, 31))
        {
            return driverTable->program;
        }
    }

    return NULL;
}


void register_driver(char* name, inode_t* executable, uint64_t extra_capabilities)
{
    if (get_driver(name))
        return;

    for (uint64_t i = 0; i < driverCount; i++)
    {
        if (driverTable[i].name[0])
            continue;

        strncpy(driverTable[i].name, name, 31);
        driverTable[i].program = create_program_with_capabilities(
            executable, name, CAP_DRIVER | extra_capabilities, 1);

        break;
    }
}

void unregister_driver(program_t* program)
{
    for (uint64_t i = 0; i < driverCount; i++)
    {
        if (driverTable[i].program == program) {
            driverTable[i].program = 0;
            driverTable[i].name[0] = 0;
        }
    }
}
