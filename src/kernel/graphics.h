#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "types.h"
#include "scheduler.h"

typedef struct {
    uint32_t fb_phys;
    uint32_t fb_pitch;
    uint16_t width;
    uint16_t height;
    uint8_t  bpp;
    uint8_t  ok;
} graphics_info_t;


typedef struct framebuffer_t {
    uint64_t address;
    uint64_t size;
    uint64_t pageCount;
    uint64_t phys_pages[1024];
    uint16_t width;
    uint16_t height;
    uint32_t pitch;
    uint8_t bpp;
} framebuffer_t;


void graphics_init(graphics_info_t* info);


// Screen Functionality
void put_pixel(uint32_t* buffer, uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b);
void flood_screen(uint8_t r, uint8_t g, uint8_t b);

uint64_t get_buffer_size(uint64_t fbID);
uint16_t get_buffer_width(uint64_t fbID);
uint16_t get_buffer_height(uint64_t fbID);
uint32_t get_buffer_pitch(uint64_t fbID);
uint8_t get_buffer_bpp(uint64_t fbID);

// putc to terminal buffer
void tputc(char c);
void oputc(char c);
void uloadc(void);
void tnewline(void);
void tscroll(void);
void tcursor_return(void);
void tclear_line(void);
void tset_text_colour(uint32_t colour);
void tclear_screen(void);


// Create a new framebuffer that the graphics engine  
// could optionally copy from onto the screen.  
// Returns an id that can be used to set the screen
//
// Maximum 2 can be made (i doubt ill need more than that)
uint64_t create_screen_framebuffer(void);
uint64_t map_framebuffer_to_program(program_t* program, uint64_t fbID);


void draw_screen_framebuffer(void);
void set_current_screen(uint64_t num);

#endif