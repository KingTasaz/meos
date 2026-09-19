#include "graphics.h"

#include "types.h"
#include "kernel.h"
#include "memory.h"

#define GFX_VIRT_BASE (KERNEL_virtualBase + 0x95000000ULL)


graphics_info_t* graphics_info;
pixel_t* screenbuffer;
uint64_t size;


void graphics_init(graphics_info_t* info)
{
    graphics_info = info;

    debug_putc('\n');
    debug_hex(info->fb_phys);
    
    // Map Graphics Buffer
    size = (uint64_t)info->fb_pitch * info->height;
    uint64_t pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;

    for (uint64_t i = 0; i < pages; i++)
        map_page(GFX_VIRT_BASE + i * PAGE_SIZE, info->fb_phys + i * PAGE_SIZE, PAGE_WRITE);

    screenbuffer = (pixel_t*)GFX_VIRT_BASE;

    flood_screen(0, 0, 255);

    halt();
}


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
            // unsupported depth — bail rather than corrupt memory
            break;
    }
}


void flood_screen(uint8_t r, uint8_t g, uint8_t b)
{
    for (uint32_t y = 0; y < graphics_info->height; y++)
        for (uint32_t x = 0; x < graphics_info->fb_pitch; x++)
            put_pixel(x, y, r, g, b);
}