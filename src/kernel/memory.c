#include "memory.h"
#include "types.h"
#include "kernel.h"


#define PAGE_SIZE 4096  // 4kb
#define BITMAP_PHYSICAL 0x100000    // start searching here for bitmap space
// 0xFFFFFFFF80100000

MemoryMapEntry* memoryMaps;
uint64_t mapCount;
uint64_t totalMemory = 0;       // total amount of installed system ram
uint64_t highestAddress = 0;    // highest acceptable memory address

uint8_t* page_bitmap;
uint64_t bitmapPhysical = 0;
uint64_t pageCount;
uint64_t bitmapSize;

uint64_t memusgtrckr_kernel_reserved = 0;
uint64_t memusgtrckr_allocated = 0;

void bitmap_set(uint64_t page)
{
    page_bitmap[page / 8] |= (1 << (page % 8));
}

void bitmap_clear(uint64_t page)
{
    page_bitmap[page / 8] &= ~(1 << (page % 8));
}

void bitmap_flood(uint64_t startpage, uint64_t endpage, byte data)
{
    uint64_t startbyte = startpage / PAGE_SIZE / 8;
    uint64_t endbyte = endpage / PAGE_SIZE / 8;

    for (uint64_t i = startbyte; i < endbyte; i++)
        page_bitmap[i] = data;
}

uint8_t bitmap_test(uint64_t page)
{
    return page_bitmap[page / 8] & (1 << (page % 8));
}

void memory_init(MemoryMapEntry* map, uint64_t count, uint64_t kernel_size)
{
    memoryMaps = map;
    mapCount = count;

    printf("Memory Map: %x, map count: %d\n", map, count);
    for (int i = 0; i < count; i++)
    {
        if (i < 7) {
            printf(
                "- index #%d: BASE %x LENGTH %x TYPE %d\n",
                i,
                map[i].base,
                map[i].length,
                map[i].type
            );
        }

        if (map[i].type == MemoryMapType_FREE) {
            uint64_t end = map[i].base + map[i].length;
            if (end > highestAddress)
                highestAddress = end;

            totalMemory += map[i].length;
        }
    }

    pageCount = (highestAddress + PAGE_SIZE - 1) / PAGE_SIZE;
    bitmapSize = (pageCount + 7) / 8;

    printf("Total Free Memory: %d Bytes (%d MiB)\n", totalMemory, totalMemory / 1024 / 1024);
    printf("Highest usable address: %x (%d MiB)\n", highestAddress, highestAddress / 1024 / 1024);
    printf("Page Count: %d\n", pageCount);
    printf("Bitmap Size: %d bytes (%d MiB)\n", bitmapSize, bitmapSize / 1024 / 1024);
    printf("Kernel vaddr: %x Kernel Size: %d sectors (%d bytes)\n", KERNEL_virtualAddr, kernel_size, kernel_size * 512);

    // Search for bitmap
    for (int i = 0; i < mapCount; i++)
    {
        if (map[i].type != MemoryMapType_FREE)
            continue;

        if (map[i].base < BITMAP_PHYSICAL)
            continue;

        uint64_t start = map[i].base;
        uint64_t end = start + map[i].length;

        // Align start to a page boundary
        start = (start + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

        if (end - start >= bitmapSize)
        {
            bitmapPhysical = start;
            break;
        }
    }

    if (!bitmapPhysical) {
        set_text_colour(0x04);
        printf("ERROR KBM1: Could not place memory bitmap\n");
        halt();
    }

    page_bitmap = (uint8_t* )(KERNEL_virtualBase + bitmapPhysical);
    printf("Memory Bitmap: %x (Virtual %x)\n", bitmapPhysical, page_bitmap);
    printf("Reserving...\n");
    
    for (int i = 0; i < mapCount; i++)
    {
        uint64_t start = map[i].base;
        uint64_t end = start + map[i].length;

        if (start >= highestAddress)
            continue;

        if (end > highestAddress)
            end = highestAddress;

        printf("Map %d from %x to %x\n", i, start, end);

        if (map[i].type != MemoryMapType_FREE) {        // non-free = fake ram
            bitmap_flood(start, end, 0xFF);
        } else {                                        // after is freegame
            bitmap_flood(start, end, 0x00);
        }
    }

    bitmap_flood(0, bitmapPhysical, 0xFF);
    for (uint64_t i = bitmapPhysical; i < bitmapPhysical + bitmapSize; i += PAGE_SIZE)
        bitmap_set(i / PAGE_SIZE);
    
    memusgtrckr_kernel_reserved = bitmapPhysical + bitmapSize;

    printf("Bitmap set.\n");

    printf("Testing Page Allocation...\n");
    void* a = alloc_page();
    void* b = alloc_page();
    void* c = alloc_page();

    printf("A: %x\n", a);
    printf("B: %x\n", b);
    printf("C: %x\n", c);

    *(uint8_t*)b = 0xDA;
    free_page(b);

    void* d = alloc_page();

    uint8_t val = *(uint8_t*)d;

    printf("D: %x (%x)\n", d, val);

    if (!(a && b && c && d)) {
        set_text_colour(0x04);
        printf("ERROR KBM2: Page allocation failure\n");
        halt();
    }

    printf("Allocation success, freeing...\n");
    free_page(a);
    free_page(c);
    free_page(d);

    printf("Memory Initialized.\n");
}

void print_all_memory_maps(void)
{
    printf("Memory Map: %x, map count: %d\n", memoryMaps, mapCount);
    for (int i = 0; i < mapCount; i++)
    {
        printf(
            "- index #%d: BASE %x LENGTH %x (%d KiB %d MiB) TYPE %d\n",
            i,
            memoryMaps[i].base,
            memoryMaps[i].length,
            memoryMaps[i].length / 1024,
            memoryMaps[i].length / 1024 / 1024,
            memoryMaps[i].type
        );
    }
}

void* alloc_page(void)
{
    // A possibly later optimization:
    // Keep track of large chunks to search for memory in
    // Once reaching the next chunk increment a counter
    // alloc_page can start searching from where the counter is
    // this lowers the maximum wait time for allocating a page
    // once the search reaches the end, immediately reset the counter
    // and start searching from the beginning again

    // similarly it could be worth making an alloc_pages() that
    // can allocate multiple pages at once slightly faster
    // because it can start looking for the next one right after the
    // previous one found a slot

    // keep note of how long before fragmentation becomes a problem

    for (uint64_t page = 0; page < pageCount; page++)
    {
        if (!bitmap_test(page))
        {
            bitmap_set(page);
            uint64_t physical = page * PAGE_SIZE;
            memusgtrckr_allocated += PAGE_SIZE;
            return (void*)(KERNEL_virtualBase + physical);
        }
    }

    return NULL;
}


void free_page(void* page)
{
    if (!page)
        return;

    uint64_t page_physical = (uint64_t)page - KERNEL_virtualBase;
    bitmap_clear(page_physical / PAGE_SIZE);
    memusgtrckr_allocated -= PAGE_SIZE;
}


void memstat(memstat_t* packet)
{
    packet->total = totalMemory;
    packet->reserved = memusgtrckr_kernel_reserved;
    packet->used = memusgtrckr_allocated;
}