#include "graphics.h"

#include "types.h"
#include "kernel.h"
#include "memory.h"
#include "glyphs.h"
#include "scheduler.h"

#define GFX_VIRT_BASE (KERNEL_virtualBase + 0x3000000ULL)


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
uint64_t spacing = 1;
uint64_t leading = 4;
uint8_t tr = 255;
uint8_t tg = 255;
uint8_t tb = 255;

char outputBuffer[256] = {0};
uint16_t outputBufferPosR = 0;
uint16_t outputBufferPosW = 0;
uint16_t outputBufferSize = 0;


void graphics_init(graphics_info_t* info)
{
    graphics_info = info;

    debug_putc('\n');
    debug_hex(info->fb_phys);
    debug_putc('\n');
    
    // Map Graphics Buffer
    size = (uint64_t)info->fb_pitch * info->height;
    uint64_t pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;

    bitmap_flood(info->fb_phys, info->fb_phys + size, 0xFF);
    external_allocation(size);

    debug_hex((uint32_t)pages);
    debug_putc('\n');

    for (uint64_t i = 0; i < pages; i++)
        map_page(GFX_VIRT_BASE + i * PAGE_SIZE, info->fb_phys + i * PAGE_SIZE, PAGE_WRITE | PAGE_PAT | PAGE_USER);

    screenbuffer = (uint32_t*)GFX_VIRT_BASE;

    flood_screen(0, 0, 0);

    create_screen_framebuffer();
    rows = graphics_info->height / (glyphHeight + leading);
    columns = graphics_info->width / (glyphWidth + spacing);

    debug_print("memdone\n");
}


__attribute__((optimize("O3")))
void put_pixel(uint32_t* buffer, uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b)
{
    if (x >= graphics_info->width || y >= graphics_info->height)
        return;

    uint8_t* row = (uint8_t*)buffer + y * graphics_info->fb_pitch;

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

    uint64_t pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint64_t kvirt = GFX_VIRT_BASE + 0x2000000ULL * (num_screens);  // any free kernel range per screen

    debug_hex(kvirt);

    debug_putc('\n');
    debug_putc('j');
    debug_hex(pages);

    for (uint64_t i = 0; i < pages; i++) {
        uint64_t phys = alloc_page();
        if (!phys) {
            debug_print("Not enough memory!\n");
            return 0;
        }
        buff->phys_pages[i] = phys;
        map_page(kvirt + i * PAGE_SIZE, phys, PAGE_WRITE | PAGE_USER);
    }

    buff->address = kvirt;
    buff->height = graphics_info->height;
    buff->width = graphics_info->width;
    buff->pitch = graphics_info->fb_pitch;
    buff->size = size;
    buff->bpp = graphics_info->bpp;
    buff->pageCount = pages;

    return num_screens-1;
}

uint64_t map_framebuffer_to_program(program_t* program, uint64_t fbID)
{
    if (fbID >= num_screens)
        return (uint64_t)-1;

    framebuffer_t* fb = &screens[fbID];
    uint64_t* pml4 = (uint64_t*)(KERNEL_virtualBase + program->cr3);

    for (uint64_t i = 0; i < fb->pageCount; i++) {
        map_page_in(pml4, SHARED_FB_VIRT_ADDR + i * PAGE_SIZE, fb->phys_pages[i], PAGE_WRITE | PAGE_USER);
        asm volatile ("invlpg (%0)" :: "r"(SHARED_FB_VIRT_ADDR + i * PAGE_SIZE) : "memory");
    }

    return SHARED_FB_VIRT_ADDR;
}

void draw_screen_framebuffer(void)
{
    fast_memcpy32(screenbuffer, (uint32_t*)screens[current_screen].address, size / 4);
}


void set_current_screen(uint64_t num)
{
    if (num + 1 > num_screens)
        return;

    debug_putc('S');
    debug_putc(' ');
    debug_hex(num);
    debug_putc('\n');

    current_screen = num;
}


uint64_t get_buffer_size(uint64_t fbID) { return screens[fbID].size; }
uint16_t get_buffer_width(uint64_t fbID) { return screens[fbID].width; }
uint16_t get_buffer_height(uint64_t fbID) { return screens[fbID].height; }
uint32_t get_buffer_pitch(uint64_t fbID) { return screens[fbID].pitch; }
uint8_t get_buffer_bpp(uint64_t fbID) { return screens[fbID].bpp; }


// MARK: Terminal
void draw_char(uint32_t x, uint32_t y, const uint8_t chardata[glyphHeight], uint8_t r, uint8_t g, uint8_t b)
{
    for (int row = 0; row < glyphHeight; row++)
        for (int col = 0; col < glyphWidth; col++)
            if (chardata[row] & (0x80 >> col))
                put_pixel((uint32_t*)screens[0].address, x + col, y + row, tr, tg, tb);
}

void tputc(char c)
{
    //debug_putc(c);

    if (!c || !num_screens)
        return;

    if (c == '\n') {
        tnewline();
        return;
    }
    
    draw_char(cursorx * (glyphWidth + spacing), cursory * (glyphHeight + leading), charmap[c].rows, 255, 255, 255);

    cursorx++;
    if (cursorx == columns)
        tnewline();
}

void tnewline(void)
{
    cursorx = 0;
    cursory++;

    if (cursory >= rows) {
        tscroll();
        if (cursory >= rows)
            cursory = rows - 1;
    }
}

void tcursor_return(void)
{
    cursorx = 0;
}

void tclear_line(void)
{
    uint64_t y = cursory * (glyphHeight + leading);
    uint32_t* dst = (uint32_t*)(screens[0].address + y * graphics_info->fb_pitch);
    fast_memset32(dst, 0xFF000000, (uint64_t)(graphics_info->fb_pitch * (glyphHeight + leading) / 4));
}

void tscroll(void)
{
    uint32_t* fb = (uint32_t*)screens[0].address;
    uint32_t pitch_px = graphics_info->fb_pitch / 4;   // pitch (bytes) -> pixels

    uint32_t* dst = fb;
    uint32_t* src = fb + (uint64_t)(glyphHeight + leading) * pitch_px;
    uint64_t move_count = (uint64_t)pitch_px * (graphics_info->height - glyphHeight - leading);

    fast_memcpy32(dst, src, move_count);

    // clear the last glyphHeight rows
    uint32_t* last_rows = fb + (uint64_t)pitch_px * (graphics_info->height - glyphHeight - leading);
    fast_memset32(last_rows, 0xFF000000, (uint64_t)pitch_px * (glyphHeight + leading));

    cursory--;
}

void tset_text_colour(uint32_t colour)
{
    tr = (colour & 0xFF0000) >> 16;
    tg = (colour & 0x00FF00) >> 8;
    tb = (colour & 0x0000FF);
}

void tclear_screen(void)
{
    fast_memset32((uint32_t*)screens[0].address, 0, screens[0].size / 4);
    cursorx = 0;
    cursory = 0;
}

void oputc(char c)
{
    debug_putc(c);
    outputBuffer[outputBufferPosW] = c;
    outputBufferPosW = (outputBufferPosW + 1) % 256;
    outputBufferSize++;
}

void uloadc(void)
{
    if (!outputBufferSize)
        return;

    while (outputBufferSize) {
        tputc(outputBuffer[outputBufferPosR]);
        outputBufferPosR = (outputBufferPosR + 1) % 256;
        outputBufferSize--;
    }

    if (!current_screen)
        draw_screen_framebuffer();
}