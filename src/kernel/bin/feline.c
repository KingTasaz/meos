#include "../ulib.h"
#include "stdio.h"

typedef struct framebuffer_t {
    uint64_t id;
    uint32_t* buffer;
    uint64_t size;
    uint16_t width;
    uint16_t height;
    uint32_t pitch;
    uint8_t bpp;
} framebuffer_t;

framebuffer_t framebuffer = {0};


__attribute__((optimize("O2")))
void fill_rect(uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, uint8_t r, uint8_t g, uint8_t b)
{
    if (framebuffer.bpp != 32)
        return;   // extend similarly for 24/16bpp if you still need them

    uint32_t color = (0xFFu << 24) | (r << 16) | (g << 8) | b;
    uint32_t max_x = (x0 + w > framebuffer.width) ? framebuffer.width : x0 + w;
    uint32_t max_y = (y0 + h > framebuffer.height) ? framebuffer.height : y0 + h;

    for (uint32_t y = y0; y < max_y; y++) {
        uint32_t* row = (uint32_t*)((uint8_t*)framebuffer.buffer + y * framebuffer.pitch);
        fast_memset32(row + x0, color, max_x - x0);
    }
}

__attribute__((optimize("O2")))
void flood_screen(uint8_t r, uint8_t g, uint8_t b)
{
    fill_rect(0, 0, framebuffer.width, framebuffer.height, r, g, b);
}

__attribute__((section(".text.start")))
void _start(char* args)
{
    framebuffer.id = create_framebuffer();

    if (!framebuffer.id) {
        println("Unable to Allocate Framebuffer\n");
        exit(1);
    }

    framebuffer.buffer = (uint32_t*)map_framebuffer(framebuffer.id);

    framebuffer.size = framebuffer_getA(framebuffer.id);
    framebuffer.width = (uint16_t)framebuffer_getB(framebuffer.id);
    framebuffer.height = (uint16_t)framebuffer_getC(framebuffer.id);
    framebuffer.pitch = (uint32_t)framebuffer_getD(framebuffer.id);
    framebuffer.bpp = (uint8_t)framebuffer_getE(framebuffer.id);

    printf("FB: %d %x %d %dx%d p%d %dbpp\n",
        framebuffer.id, framebuffer.buffer, framebuffer.size, framebuffer.width, framebuffer.height,
        framebuffer.pitch, framebuffer.bpp);

    flood_screen(255, 255, 255);
    set_framebuffer(framebuffer.id);
    upt_framebuffer();

    while (1) {
        upt_framebuffer();
        tdelay(16);
    }

    printf("Exit");
    exit(0);
}