#include "memory.h"
#include "types.h"
#include "kernel.h"


#define BITMAP_PHYSICAL 0x4000000    // start searching here for bitmap space
// 0xFFFFFFFF84000000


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

// store previous allocated page location and start searching from there
uint64_t alloc_optiz1 = 0;

static const uint64_t heap_start = 0xFFFFFFFF40000000;
static uint64_t heap_current = heap_start;

// MARK: Bitmaps
static inline void bitmap_set(uint64_t page)
{
    page_bitmap[page / 8] |= (1 << (page % 8));
}

static inline void bitmap_clear(uint64_t page)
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

// MARK: Init
__attribute__((optimize("O0")))
void memory_init(MemoryMapEntry* map, uint64_t count, uint64_t kernel_size)
{
    memoryMaps = map;
    mapCount = count;

    printf("Memory Map: %x, map count: %d\n", map, count);
    for (int i = 0; i < count; i++)
    {
        debug_putc(i + 65);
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

    debug_putc('m');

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

        debug_putc(i + 65);
        if (map[i].type != MemoryMapType_FREE)
            continue;

        if (map[i].base < 0x100000)
            continue;

        uint64_t start = map[i].base + 0x4000000;
        uint64_t end = start + map[i].length;

        // Align start to a page boundary
        start = (start + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

        if (end - start >= bitmapSize)
        {
            bitmapPhysical = start;
            break;
        }
    }

    debug_putc('m');

    if (!bitmapPhysical) {
        set_text_colour(0x04);
        printf("ERROR KBM1: Could not place memory bitmap\n");
        debug_print("ERROR KBM1: Could not place memory bitmap\n");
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

    extend_physmap(highestAddress);

    printf("Testing Page Allocation...\n");
    debug_putc('A');
    uint64_t a = alloc_page();
    uint64_t b = alloc_page();
    uint64_t c = alloc_page();
    debug_putc('a');

    printf("A: %x\n", a);
    printf("B: %x\n", b);
    printf("C: %x\n", c);

    *(uint8_t*)(KERNEL_virtualBase + b) = 0xDA;
    free_page(b);

    uint64_t d = alloc_page();

    uint8_t val = *(uint8_t*)(KERNEL_virtualBase + d);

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


    printf("Attempting to map a page...\n");
    //              0xFFFFFFFF80100000
    uint64_t virt = 0x40000000ULL;
    uint64_t vir2 = 0x40000000ULL;
    uint64_t phys = alloc_page();
    map_page(virt, phys, PAGE_WRITE);
    map_page(vir2, phys, PAGE_WRITE);
    *(uint8_t*)vir2 = 0xDC;
    printf("Expect 0xDC: %x\n", *(uint8_t*)virt);
    unmap_page(virt);
    unmap_page(vir2);
    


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

// MARK: Pages
uint64_t alloc_page(void)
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

    uint64_t max = alloc_optiz1 ? alloc_optiz1 - 1 : pageCount;

    for (uint64_t page = alloc_optiz1; page != max; page++)
    {
        if (page > pageCount)
            page = 0;

        if (!bitmap_test(page))
        {
            bitmap_set(page);
            uint64_t physical = page * PAGE_SIZE;
            memusgtrckr_allocated += PAGE_SIZE;
            alloc_optiz1 = page;
            return physical;
        }
    }

    uint8_t* x = 0;
    *x = 1;
    return 0;
}


void external_allocation(uint64_t bytes)
{
    memusgtrckr_allocated += bytes;
}

void external_deallocation(uint64_t bytes)
{
    memusgtrckr_allocated -= bytes;
}


void free_page(uint64_t page)
{
    if (!page)
        return;

    bitmap_clear(page / PAGE_SIZE);
    memusgtrckr_allocated -= PAGE_SIZE;
}

void _map_page_failure(void)
{
    set_text_colour(0x04);
    printf("ERROR KRM1: Failed to map page!\n");
    halt();
}

void _unmap_page_failure(void)
{
    set_text_colour(0x04);
    printf("ERROR KRM2: Failed to unmap page!\n");
    halt();
}

uint64_t create_address_space(void)
{
    uint64_t new_pml4_phys = alloc_page();
    uint64_t* new_pml4 = (uint64_t*)(KERNEL_virtualBase + new_pml4_phys);
    memset((char*)new_pml4, 0, PAGE_SIZE);

    // copy kernel mapping into new space
    uint64_t* master_pml4 = (uint64_t*)(KERNEL_virtualBase + 0xB000);
    uint64_t kidx = (KERNEL_virtualBase >> 39) & 0x1FF;
    new_pml4[kidx] = master_pml4[kidx];

    return new_pml4_phys;   // cr3
}

void map_page(uint64_t virtualAddress, uint64_t physicalAddress, uint64_t flags)
{
    map_page_in(current_pml4(), virtualAddress, physicalAddress, flags);
}

void map_page_in(uint64_t* pml4, uint64_t virtualAddress, uint64_t physicalAddress, uint64_t flags)
{
    uint64_t pml4_index = (virtualAddress >> 39) & 0x1FF;
    uint64_t pdpt_index = (virtualAddress >> 30) & 0x1FF;
    uint64_t pd_index   = (virtualAddress >> 21) & 0x1FF;
    uint64_t pt_index   = (virtualAddress >> 12) & 0x1FF;

    uint64_t* pdpt;
    uint64_t* pd;
    uint64_t* pt;

    if (!pml4)
        _map_page_failure();

    const uint64_t pml4_entry = pml4[pml4_index];
    if (!(pml4_entry & PAGE_PRESENT))
    {   // need to allocate a new page
        uint64_t new_table = alloc_page();
        memset((void*)(KERNEL_virtualBase + new_table), 0, PAGE_SIZE);
        pml4[pml4_index] = new_table | PAGE_PRESENT | PAGE_WRITE | PAGE_USER;
        pdpt = (uint64_t*)(KERNEL_virtualBase + new_table);
    } else
    {   // pdpt already exists
        pml4[pml4_index] |= (flags & PAGE_USER);
        pdpt = (uint64_t*)(KERNEL_virtualBase + (pml4_entry & ~0xFFFULL));
    }

    if (!pdpt || (uint64_t)pdpt == KERNEL_virtualBase)
        _map_page_failure();

    const uint64_t pdpt_entry = pdpt[pdpt_index];
    if (!(pdpt_entry & PAGE_PRESENT))
    {
        uint64_t new_table = alloc_page();
        memset((void*)(KERNEL_virtualBase + new_table), 0, PAGE_SIZE);
        pdpt[pdpt_index] = new_table | PAGE_PRESENT | PAGE_WRITE | PAGE_USER;
        pd = (uint64_t*)(KERNEL_virtualBase + new_table);
    } else
    {
        pdpt[pdpt_index] |= (flags & PAGE_USER);
        pd = (uint64_t*)(KERNEL_virtualBase + (pdpt_entry & ~0xFFFULL));
    }

    if (!pd || (uint64_t)pd == KERNEL_virtualBase)
        _map_page_failure();

    const uint64_t pd_entry = pd[pd_index];
    bool_t isNewPT = false;
    if (pd_entry & PAGE_LARGE_SIZE)
    {
        isNewPT = true;
        uint64_t new_table = alloc_page();
        memset((void*)(KERNEL_virtualBase + new_table), 0, PAGE_SIZE);
        pd[pd_index] = new_table | PAGE_PRESENT | PAGE_WRITE;
        pt = (uint64_t*)(KERNEL_virtualBase + new_table);

        uint64_t largePhysical = pd_entry & ~0x1FFFFFULL;
        for (uint64_t i = 0; i < 512; i++)
        {
            pt[i] = largePhysical + i * PAGE_SIZE | PAGE_PRESENT | PAGE_WRITE | PAGE_USER;
        }
    } else if (!(pd_entry & PAGE_PRESENT))
    {
        isNewPT = true;
        uint64_t new_table = alloc_page();
        memset((void*)(KERNEL_virtualBase + new_table), 0, PAGE_SIZE);
        pd[pd_index] = new_table | PAGE_PRESENT | PAGE_WRITE | PAGE_USER;
        pt = (uint64_t*)(KERNEL_virtualBase + new_table);
    } else
    {
        pd[pd_index] |= (flags & PAGE_USER);
        pt = (uint64_t*)(KERNEL_virtualBase + (pd_entry & ~0xFFFULL));
    }

    physicalAddress &= ~0xFFFULL; // make sure it's page-aligned
    
    
    pt[pt_index] = physicalAddress | flags | PAGE_PRESENT;

    if (1) {
        asm volatile ("invlpg (%0)" :: "r"(virtualAddress) : "memory");
    }
}


uint64_t getPhysicalAddress(uint64_t virtualAddress)
{
    return getPhysicalAddress_in(current_pml4(), virtualAddress);
}


uint64_t getPhysicalAddress_in(uint64_t* pml4, uint64_t virtualAddress)
{
    uint64_t pml4_index = (virtualAddress >> 39) & 0x1FF;
    uint64_t pdpt_index = (virtualAddress >> 30) & 0x1FF;
    uint64_t pd_index   = (virtualAddress >> 21) & 0x1FF;
    uint64_t pt_index   = (virtualAddress >> 12) & 0x1FF;

    uint64_t* pdpt;
    uint64_t* pd;
    uint64_t* pt;

    if (!pml4)
        _unmap_page_failure();

    const uint64_t pml4_entry = pml4[pml4_index];
    pdpt = (uint64_t*)(KERNEL_virtualBase + (pml4_entry & ~0xFFFULL));

    if (!pdpt)
        _unmap_page_failure();

    const uint64_t pdpt_entry = pdpt[pdpt_index];
    pd = (uint64_t*)(KERNEL_virtualBase + (pdpt_entry & ~0xFFFULL));

    if (!pd)
        _unmap_page_failure();

    const uint64_t pd_entry = pd[pd_index];
    if (pd_entry & PAGE_LARGE_SIZE)
        _unmap_page_failure();
    else
        pt = (uint64_t*)(KERNEL_virtualBase + (pd_entry & ~0xFFFULL));

    uint64_t old_address = pt[pt_index] & ~PAGE_WRITE & ~PAGE_PRESENT;
    return old_address;   
}


uint64_t unmap_page(uint64_t virtualAddress)
{
    return unmap_page_in(current_pml4(), virtualAddress);
}


uint64_t unmap_page_in(uint64_t* pml4, uint64_t virtualAddress)
{
    uint64_t pml4_index = (virtualAddress >> 39) & 0x1FF;
    uint64_t pdpt_index = (virtualAddress >> 30) & 0x1FF;
    uint64_t pd_index   = (virtualAddress >> 21) & 0x1FF;
    uint64_t pt_index   = (virtualAddress >> 12) & 0x1FF;

    uint64_t* pdpt;
    uint64_t* pd;
    uint64_t* pt;

    if (!pml4)
        _unmap_page_failure();

    const uint64_t pml4_entry = pml4[pml4_index];
    pdpt = (uint64_t*)(KERNEL_virtualBase + (pml4_entry & ~0xFFFULL));

    if (!pdpt)
        _unmap_page_failure();

    const uint64_t pdpt_entry = pdpt[pdpt_index];
    pd = (uint64_t*)(KERNEL_virtualBase + (pdpt_entry & ~0xFFFULL));

    if (!pd)
        _unmap_page_failure();

    const uint64_t pd_entry = pd[pd_index];
    if (pd_entry & PAGE_LARGE_SIZE)
        _unmap_page_failure();
    else
        pt = (uint64_t*)(KERNEL_virtualBase + (pd_entry & ~0xFFFULL));

    uint64_t old_address = pt[pt_index] & ~PAGE_WRITE & ~PAGE_PRESENT;

    pt[pt_index] = 0ULL;
    asm volatile ("invlpg (%0)" :: "r"(virtualAddress) : "memory");

    return old_address;
}


void extend_physmap(uint64_t max_physical)
{
    uint64_t* pdpt_high = (uint64_t*)(KERNEL_virtualBase + PDPT_HIGH_PHYS);
    const uint64_t GB = 1ULL * 1024 * 1024 * 1024;

    if (max_physical <= GB)
        return;

    uint64_t gigabytes_needed = (max_physical + GB - 1) / GB;

    for (uint64_t g = 1; g < gigabytes_needed; g++)
    {
        if (pdpt_high[g] & PAGE_PRESENT)
            continue;

        uint64_t new_pd_phys = alloc_page();
        uint64_t* new_pd = (uint64_t*)(KERNEL_virtualBase + new_pd_phys);
        memset((char*)new_pd, 0, PAGE_SIZE);

        uint64_t base_phys = g * GB;
        for (uint64_t e = 0; e < 512; e++)
            new_pd[e] = (base_phys + e * 0x200000ULL) | PAGE_PRESENT | PAGE_WRITE | PAGE_LARGE_SIZE;

        pdpt_high[g] = new_pd_phys | PAGE_PRESENT | PAGE_WRITE;
    }

    uint64_t cr3;
    asm volatile ("mov %%cr3, %0" : "=r"(cr3));
    asm volatile ("mov %0, %%cr3" :: "r"(cr3) : "memory");  // flush tlb
}


// MARK: Mem Ops
void memset(void* __restrict__ const dst, const byte value, const uint64_t size)
{
    for (int i = 0; i < size; i++)
        ((char*)dst)[i] = value;
}

void memcpy(const void* __restrict__ dst, const void* __restrict__ src, const uint64_t size)
{
    for (int i = 0; i < size; i++)
        ((char*)dst)[i] = ((char*)src)[i];
}


void memstat(memstat_t* packet)
{
    packet->total = totalMemory;
    packet->reserved = memusgtrckr_kernel_reserved;
    packet->used = memusgtrckr_allocated;
}


void* kmalloc_flags(uint64_t size, uint64_t flags)
{
    if (!size)
        return NULL;

    //printf("[ DEBUG ] allocating size of %d\n", size);

    size += sizeof(uint64_t);   // store size of kmalloc call right before pointer
    uint64_t mempointer = heap_current + sizeof(uint64_t);
    uint64_t numPages = 0;

    while (size)
    {
        //printf("[ DEBUG ] - creating new page\n");
        uint64_t new_page = alloc_page();
        if (!new_page)
            return NULL;    // TODO: Rollback the pages that didnt fail

        uint64_t size_offset = (size > PAGE_SIZE) ? PAGE_SIZE : size;
        //printf("[ DEBUG ] - size offset will be %d\n", size_offset);
        map_page(heap_current, new_page, PAGE_WRITE | flags);
        heap_current += PAGE_SIZE;
        size -= size_offset;

        numPages++;

        //printf("[ DEBUG ] - size remaining: %d  numPages: %d\n", size, numPages);
    }

    *(uint64_t*)(mempointer - sizeof(uint64_t)) = numPages;
    return (void*)mempointer;
}


void kfree(void* ptr)
{
    uint64_t numPages = *(uint64_t*)((uint64_t)ptr - sizeof(uint64_t));
    uint8_t* cptr = (uint8_t*)((uint64_t)ptr - sizeof(uint64_t));

    while (numPages--)
    {
        uint64_t physical = unmap_page((uint64_t)cptr);
        free_page(physical);
        cptr += PAGE_SIZE;
    }
}
