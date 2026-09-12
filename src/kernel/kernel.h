#pragma once

// Sends the CPU into an infinite state of waiting.
// Intended as a way to permanently stop processing
void halt(void);

// Print a formatted string to VGA output
void printf(const char* __restrict__ format, ...);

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