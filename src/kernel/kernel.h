#ifndef KERNEL_H
#define KERNEL_H

#define hlt asm volatile ("hlt")
#define NULL (void* )(0)

#include "types.h"

typedef struct PageFaultFrame
{
    uint64_t error_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
} PageFaultFrame;

extern byte col_white;
extern byte col_red;
extern byte col_green;
extern byte col_blue;
extern byte col_yell;
extern byte col_cyan;

// Sends the CPU into an infinite state of waiting.
// Intended as a way to permanently stop processing
void halt(void);

// Print a formatted string to VGA output
void printf(const char* __restrict__ format, ...);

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

extern uint64_t KERNEL_virtualBase;
extern uint64_t KERNEL_virtualAddr;
extern bool_t isPanic;

#endif