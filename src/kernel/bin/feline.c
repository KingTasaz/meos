#include "../ulib.h"
#include "stdio.h"


/*
        MEOS Window Manager Protocol

From program-side:
    - launch
    - acquire graphics driver
    - ask to create a window (pass in dimensions)
    - recieve window handle (containing dimensions, ebuffer, and vbuffer)
    - write graphics data to vbuffer
    - get event inputs from ebuffer
    - tell driver when to redraw window
    - eventually, tell driver to close window


From driver-side:
    - when a program requests a window:
        - validate dimensions
        - allocate buffer
        - create window handle

    - window handles:
        - contain info about windows like position, name, owner + whatever program window has

    - every frame:
        - if anything has changed, redraw buffer
        - if a window's process is no longer alive, drop its window

*/

// MARK: Structs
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

typedef struct program_t_stripped {
	char name[32];
	uint64_t id;				// index in program master array
	uint64_t rsp;				// user mode context
	uint64_t priority;			// 0 = highest, 2 = lowest
	bool_t alive;				// whether the program is still running
	int exit_code;
} program_t_stripped;


#define window_name_maxlen 32
uint64_t win_create_x = 100;
uint64_t win_create_y = 100;

typedef struct window_private {
    // Public Subsection (window_t):
    uint64_t id;        // id so user program can access window
    uint64_t width;     // window width
    uint64_t height;    // window height
    uint32_t* vbuffer;  // (width * height) pixels
    uint64_t size;      // width * height

    // Private:
    uint64_t owner;     // program_t owner handle
    char name[32];      // window name
    uint32_t* realbuffer;
    uint64_t winx;      // window x position
    uint64_t winy;      // window y position
    bool_t assigned;    // window slot assigned
} window_private;
window_private windowSlots[16] = {0};
const uint64_t maxWindows = 16;

uint8_t mailbuffer[256];


// MARK: Buffer Operations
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

/*
void draw_image(uint32_t x, uint32_t y, uint32_t* pixels, uint32_t img_w, uint32_t img_h)
{
    for (uint32_t row = 0; row < img_h; row++) {
        uint32_t* dst = (uint32_t*)((uint8_t*)framebuffer.buffer + (y + row) * framebuffer.pitch) + x;
        uint32_t* src = pixels + row * img_w;
        fast_memcpy32(dst, src, img_w);
    }
}
*/

// MARK: Window Controls
int64_t get_window_slot(void)
{
    for (uint64_t i = 0; i < maxWindows; i++)
    {
        if (!windowSlots[i].assigned) {
            return i;
        }
    }

    return -1;
}

bool_t create_window(char* name, uint64_t owner, uint64_t width, uint64_t height, window_t* handle)
{
    if (!width || !height || !name || !*name)
        return false;

    if (width > framebuffer.width)
        width = framebuffer.width;

    if (height > framebuffer.height)
        height = framebuffer.height;

    const uint64_t size = width * height * sizeof(uint32_t);
    void* vbuffer = valloc(size);
    if (!vbuffer)
        return false;
    fast_memset32(vbuffer, 0xFF00FFFF, size / 4);

    const int64_t winID = get_window_slot();
    const void* pbuffer = share_program_memory(size, vbuffer, (void*)owner);

    if (winID == -1)
        return false;

    window_private* const window = &windowSlots[winID];

    window->id = winID;
    window->realbuffer = vbuffer;
    window->width = width;
    window->height = height;
    window->size = size;
    window->owner = owner;
    window->winx = win_create_x;
    win_create_x += 300;
    window->winy = win_create_y;
    win_create_y += 50;
    for (uint64_t i = 0; i < window_name_maxlen-1; i++) {
        if (!name[i])
            break;
        window->name[i] = name[i];
    }
    window->name[window_name_maxlen-1] = '0';

    handle->id = winID;
    handle->vbuffer = (uint32_t*)pbuffer;
    handle->width = width;
    handle->height = height;
    handle->size = size;

    window->assigned = true;
    return true;
}

void handle_mail(void)
{
    uint64_t size = mrecv(mailbuffer);
    if (!size)
        return;

    graphics_interaction* rq = (graphics_interaction*)mailbuffer;
    graphics_interaction response;


    switch (rq->request)
    {
        case GRPHXRQ_CREATE_WINDOW:
            window_t win;
            bool_t success = create_window(rq->data.create_window.name,
                rq->program, rq->data.create_window.width, rq->data.create_window.height, &win);
            if (!success)
            {
                // send window fail
                return;
            }
            response.request = GRPHXRS_WINDOW_CREATED;
            response.program = rq->program;
            response.data.window_created.winData.id = win.id;
            response.data.window_created.winData.width = win.width;
            response.data.window_created.winData.height = win.height;
            response.data.window_created.winData.size = win.size;
            response.data.window_created.winData.vbuffer = win.vbuffer;
            msend(rq->program, sizeof(graphics_interaction), (uint8_t*)&response);
            return;

        case GRPHXRQ_WINDOW_DESTROY:
            return;
    }
}

void draw_windows(void)
{
    flood_screen(0, 0, 0);

    for (uint64_t i = 0; i < maxWindows; i++)
    {
        window_private* win = &windowSlots[i];

        if (!win->assigned)
            continue;

        //if (!((program_t_stripped*)win->owner)->alive) {
        //    win->assigned = false;
        //    // TODO: Unalloc window
        //    continue;
        //}

        if (win->winy > framebuffer.height)
            win->winy = -win->height;

        if (win->winx > framebuffer.width)
            win->winx = win->winx;

        for (uint64_t r = 0; r < windowSlots[i].height; r++)
        {
            if (win->winy + r >= framebuffer.height)
                continue;

            uint64_t offset_left = win->winx < 0 ? -win->winx : 0;
            uint64_t width = (win->winx + win->width > framebuffer.width) ? (framebuffer.width - win->winx) : win->width;
            width -= offset_left;

            uint32_t* dst_row = (uint32_t*)((uint8_t*)framebuffer.buffer + (win->winy + r) * framebuffer.pitch);
            uint32_t* dst = dst_row + win->winx + offset_left;

            uint32_t* src_row = win->realbuffer + r * win->width;
            uint32_t* src = src_row + offset_left;

            fast_memcpy32(dst, src, width);
        }
    }
}

// MARK: Entrypoint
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

    set_framebuffer(framebuffer.id);
    upt_framebuffer();

    // Temporary Window Testing
    //window_t w;
    //create_window("Test", (uint64_t)get_process(), 300, 300, &w);
    //fast_memset32(w.vbuffer, 0xFF00FFFF, w.size / 4);

    while (1) {
        handle_mail();
        draw_windows();
        upt_framebuffer();
        tdelay(16);

        //windowSlots[w.id].winx += 10;
        //windowSlots[w.id].winy += 20;
    }

    printf("Exit");
    exit(0);
}