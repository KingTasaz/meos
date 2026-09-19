#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "types.h"

typedef struct {
    uint32_t fb_phys;
    uint32_t fb_pitch;
    uint16_t width;
    uint16_t height;
    uint8_t  bpp;
    uint8_t  ok;
} graphics_info_t;

typedef struct pixel_t {
    uint8_t b, g, r;
} __attribute__((packed)) pixel_t;


void graphics_init(graphics_info_t* info);


// Screen Functionality
void put_pixel(uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b);
void flood_screen(uint8_t r, uint8_t g, uint8_t b);


#endif