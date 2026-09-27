#ifndef KERNEL_H
#define KERNEL_H

#define hlt asm volatile ("hlt")
#define NULL (void* )(0)

#include "types.h"
#include "scheduler.h"

typedef struct PageFaultFrame
{
    uint64_t error_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
} PageFaultFrame;

extern uint32_t col_white;
extern uint32_t col_red;
extern uint32_t col_green;
extern uint32_t col_blue;
extern uint32_t col_yell;
extern uint32_t col_cyan;

// Sends the CPU into an infinite state of waiting.
// Intended as a way to permanently stop processing
void halt(void);

// Print a formatted string to VGA output
void printf(const char* __restrict__ format, ...);
void dprintf(const char* __restrict__ format, ...);

program_t* get_driver(char* name);
void register_driver(char* name, inode_t* executable, uint64_t extra_capabilities);
void unregister_driver(program_t* program);

// Compare two strings  
// Returns 0 if they are the same, otherwise returns 1
// Eventually i will move this to a dedicated string libary
bool_t strncmp(const char* a, const char* b, uint64_t max);
void strncpy(char* dst, char* src, uint64_t max);
void strncpyb(char* dst, char* src, char** srcout, uint64_t max, char break_char);

/*
Assembly Function Calling
integers/pointers are passed through the following registers in order:
- RDI
- RSI
- RDX
- RCX
- R8
- R9
any additional arguments are put onto the stack

Floats are put into special registers XMM0-XMM7
*/

extern void putc(char c);
extern void print(const char *str, int length);
extern void clear_screen(void);
extern void newline(void);
extern void scroll_screen(void);
extern void set_text_colour(byte colour);
extern void cursor_return(void);
extern void clear_line(void);
extern uint32_t get_cursor_pos(void);
extern void set_cursor_pos(uint8_t x, uint8_t y);
extern void flush_tss(void);

void debug_putc(char c);
void debug_print(const char* s);
void debug_hex(uint64_t hex);

extern uint64_t KERNEL_virtualBase;
extern uint64_t KERNEL_virtualAddr;
extern bool_t isPanic;

typedef struct gdt_info_t {
    uint16_t a;
    uint64_t GDTaddr;
    uint16_t TSSoffset;
} __attribute__((packed)) gdt_info_t;
extern gdt_info_t gdt_info;

/*
TSS_START:
    dd 0                    ; reserved
    dq 0                    ; RSP0
    dq 0                    ; RSP1
    dq 0                    ; RSP2
    dq 0                    ; reserved
    dq 0, 0, 0, 0, 0, 0, 0  ; IST1-7
    dq 0                    ; reserved
    dw 0                    ; reserved
    dw TSS_END - TSS_START  ; IOPB offset == TSS size => no I/O bitmap present
TSS_END:
*/

typedef struct tss_t {
    uint32_t _reserved1;
    uint64_t RSP0;
    uint64_t RSP1;
    uint64_t RSP2;
    uint64_t _reserved2;
    uint64_t IST1, IST2, IST3, IST4, IST5, IST6, IST7;
    uint64_t _reserved3;
    uint16_t _reserved4;
    uint16_t IOPBoffset;
} __attribute__((packed)) tss_t;
extern tss_t* TSS;

#endif