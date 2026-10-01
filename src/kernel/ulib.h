#ifndef ULIB_H
#define ULIB_H

#define cli asm volatile ("cli")
#define sti asm volatile ("sti")

#include "kapi.h"
#include "types.h"

// ulib.c is intended for user programs, not the kernel

#define NULL ((void*)0)


// MARK: Syscalls
static inline void putc(char c)
{
    asm volatile ("int $0x80" :: "a"(SYS_PUTC), "D"((uint64_t)c));
}
static inline void dputc(char c)
{
    asm volatile ("int $0x80" :: "a"(SYS_DEBUG_PUTC), "D"((uint64_t)c));
}

static inline void println(char* s)
{
    while (*s)
        putc(*s++);
}
static inline void dprintln(char* s)
{
    while (*s)
        dputc(*s++);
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


static inline uint64_t pget_driver(char* name)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GETDRIVER), "D"(name));
    return r;
}
static inline void* get_process(void)
{
    void* r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GETDRIVER), "D"(0));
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

static inline uint64_t sbrk(uint64_t increment)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_SBRK), "D"(increment));
    return r;
}
static inline void* share_program_memory(uint64_t size, void* malloc_ptr, void* program)
{
    void* r = 0;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_MAPPROG), "D"(size), "S"(malloc_ptr), "d"(program));
    return r;
}

static inline void msend(uint64_t target, uint64_t size, uint8_t* data)
{
    asm volatile ("int $0x80" :: "a"(SYS_SEND), "D"(target), "S"(size), "d"(data));
}
static inline uint64_t mrecv(uint8_t* buffer)
{
    uint64_t r = 0;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_RECV), "D"(buffer));
    return r;
}

static inline uint64_t fgetFile(char* absolute_path)
{
    uint64_t r = 0;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GETFILE), "D"(absolute_path));
    return r;
}
static inline bool_t fread(uint64_t inode, uint64_t size, void* buffer)
{
    uint64_t r = 0;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_FREAD), "D"(inode), "S"(size), "d"(buffer));
    return (bool_t)r;
}

static inline bool_t checkalive(uint64_t process)
{
    uint64_t r = 0;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_CHECKALIVE), "D"(process));
    return (bool_t)r;
}

static inline uint64_t getticks(void)
{
    uint64_t r = 0;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GETTICKS));
    return r;
}

static inline uint64_t fileinfo(uint64_t inode, uint64_t mode)
{
    uint64_t r = 0;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_FILEINSPCT), "D"(mode), "S"(inode));
    return r;
}
static inline uint64_t folderindex(uint64_t inode, uint64_t index, char* namebuffer)
{
    uint64_t r = 0;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_FOLDERINDEX), "D"(inode), "S"(index), "d"(namebuffer));
    return r;
}

static inline void spawnA(char* absolute_path)
{
    asm volatile ("int $0x80" :: "a"(SYS_SPAWN), "D"(SYS_SPAWN_ABSOLUTE), "S"(absolute_path));
}


typedef struct {
    int32_t x, y;           // absolute screen position
    bool_t left, right, middle;
    bool_t left_edge;       // lmb up event
    bool_t left_pressed_edge; // lmb down event
} mouse_state_t;

static inline bool_t get_mouse_state(mouse_state_t* out)
{
    uint64_t r;
    asm volatile ("int $0x80" : "=a"(r) : "a"(SYS_GETMOUSE), "D"(out));
    return (bool_t)r;
}



// MARK: Memory
static inline void fast_memset32(uint32_t* dst, uint32_t value, uint64_t count)
{
    asm volatile ("rep stosl" : "+D"(dst), "+c"(count) : "a"(value) : "memory");
}

static inline void fast_memcpy32(uint32_t* dst, uint32_t* src, uint64_t count)
{
    asm volatile ("rep movsl" : "+D"(dst), "+S"(src), "+c"(count) :: "memory");
}

typedef struct malloc_header {
    uint64_t size;
    struct malloc_header* next;
    bool_t free;
} malloc_header_t;

#define MALLOC_ALIGN 16
#define HEADER_SIZE ((sizeof(malloc_header_t) + MALLOC_ALIGN - 1) & ~(MALLOC_ALIGN - 1))
#define PAGE_SIZE 4096

static malloc_header_t* free_list = 0;

static inline void* malloc(uint64_t size)
{
    if (!size)
        return NULL;
    size = (size + MALLOC_ALIGN - 1) & ~(MALLOC_ALIGN - 1);

    malloc_header_t* prev = 0;
    malloc_header_t* cur = free_list;
    while (cur) {
        if (cur->free && cur->size >= size) {
            cur->free = false;
            return (void*)((uint8_t*)cur + HEADER_SIZE);
        }
        prev = cur;
        cur = cur->next;
    }

    int64_t base = sbrk((int64_t)(HEADER_SIZE + size));
    if (base == -1)
        return NULL;

    malloc_header_t* blk = (malloc_header_t*)base;
    blk->size = size;
    blk->free = false;
    blk->next = 0;

    if (prev)
        prev->next = blk;
    else
        free_list = blk;

    return (void*)((uint8_t*)blk + HEADER_SIZE);
}

static inline void* valloc(uint64_t size)
{
    if (!size)
        return NULL;

    uint64_t cur = sbrk(0);                                  // peek, no side effects
    uint64_t aligned = (cur + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    uint64_t pad = aligned - cur;

    size = (size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    uint64_t base = sbrk((int64_t)(pad + size));
    if (base == (uint64_t)-1)
        return NULL;

    return (void*)(base + pad);
}

static inline void free(void* ptr)
{
    if (!ptr)
        return;
    malloc_header_t* blk = (malloc_header_t*)((uint8_t*)ptr - HEADER_SIZE);
    blk->free = true;
}

static inline void strcpy(char* dst, char* src)
{
    while (*src)
        *dst++ = *src++;
}

static inline bool_t strcmp(char* a, char* b)
{
    while (*a && *b)
    {
        if (*a != *b)
            return true;

        a++;
        b++;
    }

    return false;
}


// MARK: Windows
typedef struct window_t {
    uint64_t id;        // id so user program can access window
    uint64_t width;     // window width
    uint64_t height;    // window height
    uint32_t* vbuffer;  // (width * height) pixels
    uint64_t size;      // width * height
} window_t;

#define GRPHXRQ_CREATE_WINDOW       1       // request to create a window
#define GRPHXRS_WINDOW_CREATED      2       // window is created
#define GRPHXRQ_WINDOW_DESTROY      3       // destroy my window
#define GRPHXRS_INPUT_EVENT         4       // window event (from driver)
#define GRPHXRQ_WINDOW_RESIZE       5       // ask to resize window (unhandled)
#define GRPHXEV_KEYBIND             6       // keybind sent from kernel

typedef struct graphics_interaction {
    uint64_t program;
    uint64_t request;
    union data {
        struct create_window {
            char name[32];
            uint64_t width;
            uint64_t height;
        } create_window;

        struct window_created {
            window_t winData;
        } window_created;

        struct destroy_window {
            uint64_t window_id;
        } destroy_window;

        struct window_event {
            uint64_t window_id;
            int32_t local_x, local_y;   // window-relative mouse position
            bool_t left, middle, right;
            bool_t left_edge, left_pressed_edge;
            char key;
        } window_event;

        struct keybind {
            bool_t shl, shr, ctl, alt, sup;
            char key;
        } keybind;
    } data;
} graphics_interaction;

#endif