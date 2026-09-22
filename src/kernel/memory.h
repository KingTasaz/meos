#ifndef MEMORY_H
#define MEMORY_H

#include "types.h"
#include "kernel.h"

#define PAGE_SIZE 4096  // 4kb

/*
Kernel Memory Mappings

0x0000-0000-0000-0000
            4000-0000  :  page mapping test 1
            4000-1000  :  page mapping test 2

0xFFFF-FFFF-4000-0000  :  kmalloc heap
                |
                |  1 GB
                |
0xFFFF-FFFF-8000-0000  :  Base Address
                |
            8000-B000  :  Kernel PML4
            8000-E000  :  Kernel PDPT High
                |  *
            8071-0000  :  Kernel code end
                |  *
            8410-0000  :  Bitmap (probably)

0xFFFF-FFFF-9000-0000  :  Task Stack Base (never used?)
                | 1 GB
0xFFFF-FFFF-A000-0000  :  Video Memory







*/





#define PAGE_PRESENT    (1 << 0)   // Bit 0 => Page present
#define PAGE_WRITE      (1 << 1)   // Bit 1 => Page writable
#define PAGE_USER       (1 << 2)   // Bit 2 => User memory region
#define PAGE_LARGE_SIZE (1 << 7)   // Bit 7 => 2MB page size, ignore PT

#define IA32_PAT_MSR 0x277
#define PAGE_PAT (1 << 7)

#define PML4_VIRTUAL (KERNEL_virtualBase + 0xB000)
#define MASTER_PML4_PHYS 0xB000
#define PDPT_HIGH_PHYS    0xE000

void extend_physmap(uint64_t max_physical);

typedef struct memstat_t {
    uint64_t total;
    uint64_t used;
    uint64_t reserved;
} memstat_t;

// initialize OS memory structure
void memory_init(MemoryMapEntry* map, uint64_t count, uint64_t kernel_size);

void print_all_memory_maps(void);

// Lazily fill all bitmap pages in a region  
// may end up filling less than desired? or more.
void bitmap_flood(uint64_t startpage, uint64_t endpage, byte data);

void external_allocation(uint64_t bytes);
void external_deallocation(uint64_t bytes);

static inline uint64_t* current_pml4(void)
{
    uint64_t cr3;
    asm volatile ("mov %%cr3, %0" : "=r"(cr3));
    return (uint64_t*)(KERNEL_virtualBase + (cr3 & ~0xFFFULL));
}

static inline uint64_t current_cr3(void)
{
    uint64_t cr3;
    asm volatile ("mov %%cr3, %0" : "=r"(cr3));
    return cr3;
}

static inline void set_cr3(uint64_t cr3)
{
    asm volatile ("mov %0, %%cr3" :: "r"(cr3) : "memory");
}

// Attempt to allocate a 4 KiB page of ram  
// Returns NULL on failure
uint64_t alloc_page(void);

// Free a page of ram
void free_page(uint64_t page);

// Get the physical mapping from a virtual address  
// useful to ensure pages arent staying allocated after unmapping
uint64_t getPhysicalAddress(uint64_t virtualAddress);
uint64_t getPhysicalAddress_in(uint64_t* pml4, uint64_t virtualAddress);

// Map a virtual address to a physical one
void map_page(uint64_t virtualAddress, uint64_t physicalAddress, uint64_t flags);
void map_page_in(uint64_t* pml4, uint64_t virtualAddress, uint64_t physicalAddress, uint64_t flags);
uint64_t unmap_page(uint64_t virtualAddress);
uint64_t unmap_page_in(uint64_t* pml4, uint64_t virtualAddress);

// Fill a packet with diagnostics about current memory usage  
// This is done via passing a pointer because as i am making
// this function I havent actually created malloc()
void memstat(memstat_t* packet);

// Fill a region of memory with a singular repeating value
void memset(void* __restrict__ const dst, const byte value, const uint64_t size);
void memcpy(const void* __restrict__ dst, const void* __restrict__ src, const uint64_t size);

static inline void fast_memset32(uint32_t* dst, uint32_t value, uint64_t count)
{
    asm volatile ("rep stosl" : "+D"(dst), "+c"(count) : "a"(value) : "memory");
}

static inline void fast_memcpy32(uint32_t* dst, uint32_t* src, uint64_t count)
{
    asm volatile ("rep movsl" : "+D"(dst), "+S"(src), "+c"(count) :: "memory");
}

static inline void fast_memcpy32_backward(uint32_t* dst, const uint32_t* src, uint64_t count)
{
    dst += count - 1;
    src += count - 1;
    asm volatile (
        "std\n"
        "rep movsl\n"
        "cld\n"
        : "+D"(dst), "+S"(src), "+c"(count)
        :
        : "memory"
    );
}


void* kmalloc_flags(uint64_t size, uint64_t flags);

// Allocate a chunk of virtual memory from the heap
static inline void* kmalloc(uint64_t size) { return kmalloc_flags(size, 0); }

// Free a chunk of virtual memory from the heap
void kfree(void* ptr);

uint64_t create_address_space(void);

#endif