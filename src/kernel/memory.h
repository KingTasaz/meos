#ifndef MEMORY_H
#define MEMORY_H

#include "types.h"

typedef struct memstat_t {
    uint64_t total;
    uint64_t used;
    uint64_t reserved;
} memstat_t;

// initialize OS memory structure
void memory_init(MemoryMapEntry* map, uint64_t count, uint64_t kernel_size);

void print_all_memory_maps(void);

// Attempt to allocate a 4 KiB page of ram  
// Returns NULL on failure
void* alloc_page(void);

// Free a page of ram
void free_page(void* page);

// Fill a packet with diagnostics about current memory usage  
// This is done via passing a pointer because as i am making
// this function I havent actually created malloc()
void memstat(memstat_t* packet);

#endif