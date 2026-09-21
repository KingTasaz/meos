#ifndef ULIB_H
#define ULIB_H

#include "kapi.h"
#include "types.h"

// ulib.c is intended for user programs, not the kernel


static inline void putc(char c)
{
    asm volatile ("int $0x80" :: "a"(SYS_PUTC), "D"((uint64_t)c));
}

static inline char getchar(void)
{
    char c;
    asm volatile ("int $0x80" : "=a"(c) : "a"(SYS_GETCHAR));
    return c;
}

static inline void exit(int code)
{
    //asm volatile ("xor %rax, %rax");
    //asm volatile ("mov $1, %rdi");
    //asm volatile ("int $0x80");

    asm volatile ("int $0x80" :: "a"(SYS_EXIT), "D"((uint64_t)code));
    __builtin_unreachable();
}

static inline void tdelay(uint64_t milliseconds)
{
    asm volatile ("int $0x80" :: "a"(SYS_DELAY), "D"(milliseconds));
}

static inline uint64_t create_framebuffer(void)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_CFB));
    return r;
}

#endif