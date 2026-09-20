#include "graphics.h"

#include "types.h"
#include "kernel.h"
#include "memory.h"

#define GFX_VIRT_BASE (KERNEL_virtualBase + 0x95000000ULL)


graphics_info_t* graphics_info;
uint32_t* screenbuffer;
uint64_t size;


framebuffer_t screens[2];
uint64_t num_screens = 0;
uint64_t current_screen = 0;

// Kernel Terminal Data
uint64_t rows = 0;
uint64_t columns = 0;
uint64_t cursorx = 0;
uint64_t cursory = 0;
char currentLine[256];


void graphics_init(graphics_info_t* info)
{
    graphics_info = info;

    debug_putc('\n');
    debug_hex(info->fb_phys);
    debug_putc('\n');
    
    // Map Graphics Buffer
    size = (uint64_t)info->fb_pitch * info->height;
    uint64_t pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;

    bitmap_flood(info->fb_phys, info->fb_phys + pages, 0xFF);
    external_allocation(size);

    debug_hex((uint32_t)pages);
    debug_putc('\n');

    for (uint64_t i = 0; i < pages; i++)
        map_page(GFX_VIRT_BASE + i * PAGE_SIZE, info->fb_phys + i * PAGE_SIZE, PAGE_WRITE | PAGE_PAT);

    screenbuffer = (uint32_t*)GFX_VIRT_BASE;

    flood_screen(0, 0, 0);

    create_screen_framebuffer();
    debug_print("memdone\n");
}


__attribute__((optimize("O3")))
void put_pixel(uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b)
{
    if (x >= graphics_info->width || y >= graphics_info->height)
        return;

    uint8_t* row = (uint8_t*)screenbuffer + y * graphics_info->fb_pitch;

    switch (graphics_info->bpp) {
        case 32: {
            uint32_t* px = (uint32_t*)row;
            px[x] = (0xFF << 24) | (r << 16) | (g << 8) | b;
            break;
        }
        case 24: {
            uint8_t* px = row + x * 3;
            px[0] = b;
            px[1] = g;
            px[2] = r;
            break;
        }
        case 16: {
            uint16_t* px = (uint16_t*)row;
            px[x] = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);   // RGB565
            break;
        }
        default:
            // unsupported depth
            break;
    }
}


__attribute__((optimize("O2")))
void fill_rect(uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, uint8_t r, uint8_t g, uint8_t b)
{
    if (graphics_info->bpp != 32)
        return;   // extend similarly for 24/16bpp if you still need them

    uint32_t color = (0xFFu << 24) | (r << 16) | (g << 8) | b;
    uint32_t max_x = (x0 + w > graphics_info->width) ? graphics_info->width : x0 + w;
    uint32_t max_y = (y0 + h > graphics_info->height) ? graphics_info->height : y0 + h;

    for (uint32_t y = y0; y < max_y; y++) {
        uint32_t* row = (uint32_t*)((uint8_t*)screenbuffer + y * graphics_info->fb_pitch);
        fast_memset32(row + x0, color, max_x - x0);
    }
}

__attribute__((optimize("O2")))
void flood_screen(uint8_t r, uint8_t g, uint8_t b)
{
    fill_rect(0, 0, graphics_info->width, graphics_info->height, r, g, b);
}


uint64_t create_screen_framebuffer(void)
{
    if (num_screens == 2)
        return 0;

    debug_print("Creating new screen framebuffer...\n");
    framebuffer_t* buff = &screens[num_screens++];

    buff->address = (uint64_t)kmalloc_flags(size, PAGE_WRITE | PAGE_USER);

    if (!buff->address) {
        debug_print("Not enough memory!\n");
        return 0;
    }

    buff->height = graphics_info->height;
    buff->width = graphics_info->width;
    buff->pitch = graphics_info->fb_pitch;
    buff->size = size;
    buff->bpp = graphics_info->bpp;

    return num_screens-1;
}

void draw_screen_framebuffer(void)
{
    if (current_screen+1 > num_screens)
        return;

    fast_memcpy32(screenbuffer, (uint32_t*)screens[current_screen].address, size);
}


void set_current_screen(uint64_t num)
{
    if (num + 1 > num_screens)
        return;

    current_screen = num;
}