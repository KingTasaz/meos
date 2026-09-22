#ifndef ULIB_H
#define ULIB_H

#include "kapi.h"
#include "types.h"

// ulib.c is intended for user programs, not the kernel


// MARK: Syscalls
static inline void putc(char c)
{
    asm volatile ("int $0x80" :: "a"(SYS_PUTC), "D"((uint64_t)c));
}

static inline void println(char* s)
{
    while (*s)
        putc(*s++);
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
static inline uint64_t map_framebuffer(uint64_t fbID)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_MAP), "S"(fbID));
    return r;
}

static inline uint64_t framebuffer_getA(uint64_t fbID)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_GEa), "S"(fbID));
    return r;
}
static inline uint64_t framebuffer_getB(uint64_t fbID)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_GEb), "S"(fbID));
    return r;
}
static inline uint64_t framebuffer_getC(uint64_t fbID)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_GEc), "S"(fbID));
    return r;
}
static inline uint64_t framebuffer_getD(uint64_t fbID)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_GEd), "S"(fbID));
    return r;
}
static inline uint64_t framebuffer_getE(uint64_t fbID)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_GEe), "S"(fbID));
    return r;
}

static inline void set_framebuffer(uint64_t fbID)
{
    asm volatile ("int $0x80" :: "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_SET), "S"(fbID));
}

static inline void upt_framebuffer(void)
{
    asm volatile ("int $0x80" :: "a"(SYS_GRAPHICS), "D"(SYS_GRAPHICS_UPT));
}


static inline uint64_t get_driver(char* name)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GETDRIVER), "D"(name));
    return r;
}
static inline uint64_t get_program_by_index(uint64_t index, program_info_t* program)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GETPROGRAM), "D"(index), "S"(program));
    return r;
}
static inline uint64_t get_number_programs(void)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GETNPROG));
    return r;
}



// MARK: Memory
static inline void fast_memset32(uint32_t* dst, uint32_t value, uint64_t count)
{
    asm volatile ("rep stosl" : "+D"(dst), "+c"(count) : "a"(value) : "memory");
}

#endif