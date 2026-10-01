#include "../ulib.h"
#include "stdio.h"
#include "../glyphs.h"
#include "../glyphs.c"

#define TITLEBAR_HEIGHT 20
#define TITLEBAR_COLOR_FOCUSED   0x3B6EA5
#define TITLEBAR_COLOR_UNFOCUSED 0x5A5A5A
#define BORDER_COLOR 0x202020
#define CLOSE_BTN_SIZE 20

typedef uint64_t inode_t;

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
    uint64_t id;
    uint64_t rsp;
    uint64_t priority;
    bool_t alive;
    int exit_code;
} program_t_stripped;

#define window_name_maxlen 32
uint64_t win_create_x = 100;
uint64_t win_create_y = 100;

typedef struct window_private {
    uint64_t id;
    uint64_t width;      // content width (excludes decoration)
    uint64_t height;      // content height
    uint32_t* vbuffer;
    uint64_t size;

    uint64_t owner;
    char name[32];
    uint32_t* realbuffer;
    int64_t winx, winy;
    bool_t assigned;
} window_private;

window_private windowSlots[16] = {0};
const uint64_t maxWindows = 16;

#define ICON_SIZE 32

typedef struct desktop_item {
    char label[32];
    char path[64];
    int32_t x, y;
    uint32_t pixels[ICON_SIZE * ICON_SIZE];   // 32x32x32 bitmap
    bool_t selected;
} desktop_item;

desktop_item Desktop[32] = {0};
uint64_t desktopItems = 0;
const uint64_t desktop_item_padX = 16;
const uint64_t desktop_item_padY = 24;

// window z-ordering
int64_t zorder[16] = {0};
uint64_t num_windows = 0;

int64_t focused_window = -1;   // slot index, or -1

bool_t super_menu_open = false;

// drag state
bool_t dragging = false;
int64_t drag_window = -1;
int32_t drag_offset_x = 0, drag_offset_y = 0;

int32_t mx, my = 0;

volatile uint64_t previousClickTicks = 0;
const uint64_t doubleclickCutoff = 250; // 500ms
volatile uint64_t previousdoubleClick = 0;
const uint64_t doubleclickDebounce = 500;     // 1s

uint8_t mailbuffer[256] = {0};

typedef struct bmp_header {
    uint16_t magic;
    uint32_t size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t offset;
} __attribute__ ((packed)) bmp_header;

typedef struct img_header {
   unsigned int biSize;
   int biWidth;
   int biHeight;
   unsigned short int biPlanes;
   unsigned short int biBitCount;
   unsigned int biCompression;
   unsigned int biSizeImage;
   int biXPelsPerMeter;
   int biYPelPerMeter;
   unsigned int biClrUsed;
   unsigned int biClrImportant;  
} __attribute__ ((packed)) img_header;


uint32_t* desktopBackground = 0;
uint64_t desktopWidth, desktopHeight;
uint32_t* taskbarSuper = 0;
uint64_t superWidth = 32, superHeight = 32;


// MARK: Buffer Operations
__attribute__((optimize("O3")))
void put_pixel(uint32_t* buffer, uint32_t x, uint32_t y, uint8_t r, uint8_t g, uint8_t b)
{
    if (x >= framebuffer.width || y >= framebuffer.height)
        return;

    uint8_t* row = (uint8_t*)buffer + y * framebuffer.pitch;

    switch (framebuffer.bpp) {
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
    if (framebuffer.bpp != 32)
        return;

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

__attribute__((optimize("O2")))
void draw_char(uint32_t x, uint32_t y, const uint8_t chardata[glyphHeight], uint8_t r, uint8_t g, uint8_t b)
{
    for (int row = 0; row < glyphHeight; row++)
        for (int col = 0; col < glyphWidth; col++)
            if (chardata[row] & (0x80 >> col))
                put_pixel(framebuffer.buffer, x + col, y + row, r, g, b);
}

#define POS_CENTER 0xFFFFFFFF90000000ULL
void draw_pixel_buffer(uint64_t x0, uint64_t y0, uint64_t w, uint64_t h, uint32_t* buffer, uint64_t buffwidth, uint64_t buffheight)
{
    if (!buffer || !buffwidth || !buffheight)
        return;

    if (!w)
        w = buffwidth;
    if (!h)
        h = buffheight;

    if (x0 == POS_CENTER)
        x0 = framebuffer.width / 2 - w / 2;
    if (y0 == POS_CENTER)
        y0 = framebuffer.height / 2 - h / 2;

    uint64_t x_ratio = ((uint64_t)buffwidth  << 16) / w;
    uint64_t y_ratio = ((uint64_t)buffheight << 16) / h;
    for (uint32_t y = 0; y < h; y++)
    {
        uint32_t src_y = (uint32_t)((y * y_ratio) >> 16);
        if (src_y >= buffheight)
            src_y = buffheight - 1;

        uint32_t* row = (uint32_t*)buffer + (uint64_t)(src_y) * (buffwidth);
        uint32_t* dst_row = (uint32_t*)((uint8_t*)framebuffer.buffer + (y + y0) * framebuffer.pitch);

        for (uint32_t x = 0; x < w; x++)
        {
            uint32_t src_x = (uint32_t)((x * x_ratio) >> 16);
            if (src_x >= buffwidth)
                src_x = buffwidth - 1;

            dst_row[x + x0] = row[src_x];
        }
    }
}


// MARK: File Operations
inode_t getIconFromFile(char* file)
{
    // take in an aboslute or relative path
    // searches for the file extension to determine desktop icon
    // maybe one day ill allow inodes to have custom icons

    char extension[16];
    uint64_t extlen = 0;

    char* start = file;
    while (*file)
        file++;

    dputc(',');

    file--;
    while (file != start && *file != '.' && *file != '/')
    {
        dputc(',');
        extension[extlen++] = *file;
        file--;
    }

    if (!extlen)
        return 0;

    dputc('<');

    dprintln(extension);

    if (!strcmp(extension, "pmb"))
        return fgetFile("/sys/icons/img.mico");

    dputc('/');

    return 0;
} 

bool_t loadBitmapToPixelBuffer(inode_t bitmap, uint32_t* buffer)
{
    if (!bitmap)
        return 1;

    uint64_t size = fileinfo(bitmap, SYS_FILEINSPCT_SIZE);
    uint8_t* bitmapData = malloc(size);
    if (!bitmapData)
        return 1;

    fread(bitmap, size, bitmapData);

    bmp_header* bmp = (bmp_header*)bitmapData;
    img_header* img = (img_header*)((uint64_t)bitmapData + sizeof(bmp_header));

    uint8_t* pixels = (uint8_t*)bitmapData + bmp->offset;
    uint32_t row_bytes = ((img->biWidth * 3 + 3) & ~3);

    for (uint64_t y = 0; y < img->biHeight; y++)
    {
        uint64_t src_y = img->biHeight < 0 ? y : (img->biHeight - 1 - y);

        for (uint64_t x = 0; x < img->biWidth; x++)
        {
            uint8_t R = pixels[src_y * row_bytes + x * 3 + 0] & 0xFF;
            uint8_t G = pixels[src_y * row_bytes + x * 3 + 1] & 0xFF;
            uint8_t B = pixels[src_y * row_bytes + x * 3 + 2] & 0xFF;

            buffer[y * img->biWidth + x] = (0xFFu << 24) | (B << 16) | (G << 8) | R;
        }
    }

    free(bitmapData);

    return 0;
}

bool_t loadBitmapToDesktopPixelBuffer(inode_t bitmap)
{
    if (!bitmap)
        return 1;

    uint64_t size = fileinfo(bitmap, SYS_FILEINSPCT_SIZE);
    uint8_t* bitmapData = malloc(size);
    if (!bitmapData)
        return 1;

    fread(bitmap, size, bitmapData);

    bmp_header* bmp = (bmp_header*)bitmapData;
    img_header* img = (img_header*)((uint64_t)bitmapData + sizeof(bmp_header));

    if (desktopBackground)
        free(desktopBackground);

    desktopBackground = malloc(img->biWidth * img->biHeight * 4);
    desktopWidth = img->biWidth;
    desktopHeight = img->biHeight;

    uint8_t* pixels = (uint8_t*)bitmapData + bmp->offset;
    uint32_t row_bytes = ((img->biWidth * 3 + 3) & ~3);

    for (uint64_t y = 0; y < img->biHeight; y++)
    {
        uint64_t src_y = img->biHeight < 0 ? y : (img->biHeight - 1 - y);
        // this detection is either broken or wrong cuz desktop image is upsidedown when icons arent

        for (uint64_t x = 0; x < img->biWidth; x++)
        {
            uint8_t R = pixels[src_y * row_bytes + x * 3 + 0] & 0xFF;
            uint8_t G = pixels[src_y * row_bytes + x * 3 + 1] & 0xFF;
            uint8_t B = pixels[src_y * row_bytes + x * 3 + 2] & 0xFF;

            desktopBackground[y * img->biWidth + x] = (0xFFu << 24) | (B << 16) | (G << 8) | R;
        }
    }

    free(bitmapData);

    return 0;
}


// MARK: Destkop
void load_desktop_files(void)
{
    desktopItems = 0;

    uint64_t desktop = fgetFile("/usr/Desktop");
    uint64_t numitems = fileinfo(desktop, SYS_FILEINSPCT_CHILDREN);

    for (uint64_t i = 0; i < numitems; i++)
    {
        char name[32];
        uint64_t child = folderindex(desktop, i, name);
        if (!child)
            continue;

        desktop_item* item = &Desktop[desktopItems];
        item->x = 20 + 100 * (desktopItems / 10);
        item->y = 30 + 100 * (desktopItems % 10);
        strcpy(item->path, "/bin/upt");
        strcpy(item->label, name);
        
        fast_memset32(item->pixels, 0xFFFF0000, 32 * 32);
        inode_t extensionImage = getIconFromFile(name);
        loadBitmapToPixelBuffer(extensionImage, item->pixels);

        desktopItems++;
    }

    if (taskbarSuper)
        free(taskbarSuper);

    taskbarSuper = malloc(superWidth * superHeight * 4);

    inode_t superimage = fgetFile("/usr/config/super.bmp");
    if (superimage)
        loadBitmapToPixelBuffer(superimage, taskbarSuper);
}

void load_desktop_image(void)
{
    inode_t image = fgetFile("/usr/config/home.bmp");

    if (!image)
        return;

    loadBitmapToDesktopPixelBuffer(image);
}

desktop_item* hit_desktop(int32_t x, int32_t y)
{
    const int32_t padX = (int32_t)desktop_item_padX;
    const int32_t padY = (int32_t)desktop_item_padY;

    for (int32_t i = (int32_t)desktopItems - 1; i >= 0; i--)
    {
        desktop_item* d = &Desktop[i];

        if (x >= (int32_t)d->x - padX && x < (int32_t)d->x + ICON_SIZE + padX &&
            y >= (int32_t)d->y - padY && y < (int32_t)d->y + ICON_SIZE + padY)
            return d;
    }

    return NULL;
}


// MARK: Z-ordering
void zorder_remove(int64_t slot)
{
    for (uint64_t i = 0; i < num_windows; i++) {
        if (zorder[i] != slot)
            continue;
        for (uint64_t k = i; k < num_windows - 1; k++)
            zorder[k] = zorder[k + 1];
        num_windows--;
        return;
    }
}

void zorder_raise(int64_t slot)
{
    zorder_remove(slot);
    zorder[num_windows++] = slot;
    focused_window = slot;
}


// MARK: Window Controls
__attribute__((optimize("O2")))
int64_t get_window_slot(void)
{
    for (uint64_t i = 0; i < maxWindows; i++)
        if (!windowSlots[i].assigned)
            return i;
    return -1;
}

bool_t create_window(char* name, uint64_t owner, uint64_t width, uint64_t height, window_t* handle)
{
    if (!width || !height || !name || !*name)
        return false;

    if (width > framebuffer.width)
        width = framebuffer.width;
    if (height > framebuffer.height - TITLEBAR_HEIGHT)
        height = framebuffer.height - TITLEBAR_HEIGHT;

    const int64_t winID = get_window_slot();
    if (winID == -1)
        return false;

    const uint64_t size = width * height * sizeof(uint32_t);
    void* vbuffer = valloc(size);
    if (!vbuffer)
        return false;
    fast_memset32(vbuffer, 0xFF00FFFF, size / 4);

    const void* pbuffer = share_program_memory(size, vbuffer, (void*)owner);
    if (!pbuffer)
        return false;

    window_private* const window = &windowSlots[winID];
    window->id = winID;
    window->realbuffer = vbuffer;
    window->width = width;
    window->height = height;
    window->size = size;
    window->owner = owner;
    window->winx = win_create_x;
    win_create_x = (win_create_x + 300) % (framebuffer.width > 400 ? framebuffer.width - 300 : 100);
    window->winy = win_create_y + TITLEBAR_HEIGHT;
    win_create_y = (win_create_y + 50) % (framebuffer.height > 300 ? framebuffer.height - 300 : 100);

    for (uint64_t i = 0; i < window_name_maxlen - 1; i++) {
        if (!name[i]) break;
        window->name[i] = name[i];
    }
    window->name[window_name_maxlen - 1] = '\0';

    handle->id = winID;
    handle->vbuffer = (uint32_t*)pbuffer;
    handle->width = width;
    handle->height = height;
    handle->size = size;

    window->assigned = true;
    zorder_raise(winID);   // new windows come up focused on top
    return true;
}

void destroy_window(uint64_t winID)
{
    if (winID >= maxWindows || !windowSlots[winID].assigned)
        return;

    windowSlots[winID].assigned = false;
    zorder_remove((int64_t)winID);
    if (focused_window == (int64_t)winID)
        focused_window = num_windows ? zorder[num_windows - 1] : -1;

    // NOTE: this does not unmap the shared pages from the owner's address
    // space or free the realbuffer.
    // That requires another syscall because its handled in the kernel
}


// MARK: Hit testing
__attribute__((optimize("O2")))
int64_t hit_test(int32_t x, int32_t y)
{
    for (int64_t i = (int64_t)num_windows - 1; i >= 0; i--)
    {
        window_private* w = &windowSlots[zorder[i]];
        int64_t top = w->winy - TITLEBAR_HEIGHT;
        if (x >= w->winx && x < w->winx + (int64_t)w->width && y >= top && y < w->winy + (int64_t)w->height)
            return zorder[i];
    }
    return -1;
}

__attribute__((optimize("O2")))
bool_t hit_titlebar(window_private* w, int32_t x, int32_t y)
{
    int64_t top = w->winy - TITLEBAR_HEIGHT;
    return x >= w->winx && x < w->winx + (int64_t)w->width &&
           y >= top && y < w->winy;
}

__attribute__((optimize("O2")))
bool_t hit_close_button(window_private* w, int32_t x, int32_t y)
{
    int64_t btn_x = w->winx + (int64_t)w->width - CLOSE_BTN_SIZE;
    int64_t btn_y = w->winy - TITLEBAR_HEIGHT;
    return x >= btn_x && x < btn_x + TITLEBAR_HEIGHT && y >= btn_y && y < btn_y + TITLEBAR_HEIGHT;
}


// MARK: Input processing
// Called once per frame. Drives focus, drag, and per-window event delivery.
__attribute__((optimize("O2")))
void process_input(void)
{
    mouse_state_t m;
    if (!get_mouse_state(&m))
        return;

    mx = m.x;
    my = m.y;

    bool_t is_double_left = 0;

    if (m.left_pressed_edge)
    {
        uint64_t time = getticks();
        if (time - previousClickTicks <= doubleclickCutoff) {
            if (time - previousdoubleClick > doubleclickDebounce) {
                is_double_left = 1;
                previousdoubleClick = time;
            }
        }
        previousClickTicks = time;

        int64_t hit = hit_test(m.x, m.y);
        desktop_item* hitD = hit_desktop(m.x, m.y);

        if (hit != -1)
        {
            window_private* w = &windowSlots[hit];

            if (hit_close_button(w, m.x, m.y)) {
                graphics_interaction notice;
                notice.request = GRPHXRQ_WINDOW_DESTROY;
                notice.data.destroy_window.window_id = hit;
                msend(w->owner, sizeof(notice), (uint8_t*)&notice);
                return;
            }

            zorder_raise(hit);

            if (hit_titlebar(w, m.x, m.y)) {
                dragging = true;
                drag_window = hit;
                drag_offset_x = (int32_t)(m.x - w->winx);
                drag_offset_y = (int32_t)(m.y - (w->winy - TITLEBAR_HEIGHT));
            }
        }
        else if (hitD)
        {
            if (!is_double_left) {
                for (uint64_t i = 0; i < desktopItems; i++)
                    Desktop[i].selected = false;
                hitD->selected = true;
            }

            if (is_double_left && hitD->selected)
                spawnA(hitD->path);
            else {
                for (uint64_t i = 0; i < desktopItems; i++)
                    Desktop[i].selected = false;
                hitD->selected = true;
            }
            focused_window = -1;
        } else {
            for (uint64_t i = 0; i < desktopItems; i++)
                Desktop[i].selected = false;
            focused_window = -1;
        }
    }

    if (m.left_edge)   // button released
        dragging = false;

    if (dragging && drag_window != -1)
    {
        window_private* w = &windowSlots[drag_window];
        w->winx = m.x - drag_offset_x;
        w->winy = (m.y - drag_offset_y) + TITLEBAR_HEIGHT;
    }

    // deliver events
    if (focused_window != -1)
    {
        window_private* w = &windowSlots[focused_window];
        bool_t inside = (m.x >= w->winx && m.x < w->winx + (int64_t)w->width &&
                          m.y >= w->winy && m.y < w->winy + (int64_t)w->height);

        graphics_interaction ev;
        ev.request = GRPHXRS_INPUT_EVENT;
        ev.data.window_event.window_id = focused_window;
        ev.data.window_event.local_x = inside ? (int32_t)(m.x - w->winx) : -1;
        ev.data.window_event.local_y = inside ? (int32_t)(m.y - w->winy) : -1;
        ev.data.window_event.left = m.left;
        ev.data.window_event.right = m.right;
        ev.data.window_event.middle = m.middle;
        ev.data.window_event.left_pressed_edge = m.left_pressed_edge;
        ev.data.window_event.left_edge = m.left_edge;
        msend(w->owner, sizeof(ev), (uint8_t*)&ev);
    }
}


// MARK: Compositing
__attribute__((optimize("O2")))
void draw_titlebar(window_private* w, bool_t focused)
{
    uint32_t color = focused ? TITLEBAR_COLOR_FOCUSED : TITLEBAR_COLOR_UNFOCUSED;
    int64_t x = w->winx, y = w->winy - TITLEBAR_HEIGHT;

    if (x < 0 || y < 0)
        return;

    fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w->width, TITLEBAR_HEIGHT,
        (color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF);

    // text
    char* title = w->name;
    uint64_t tx = x + 5;
    uint64_t ty = y + 3;
    while (*title) {
        draw_char(tx, ty, charmap[*title++].rows, 0, 0, 0);
        tx += glyphWidth + 1;
    }

    // Close button: small red square in the titlebar's top-right corner
    int64_t btn_x = x + (int64_t)w->width - CLOSE_BTN_SIZE;
    fill_rect((uint32_t)btn_x, (uint32_t)y, CLOSE_BTN_SIZE, TITLEBAR_HEIGHT, 0xC0, 0x30, 0x30);

    // NOTE: drawing text (window title) but im too lazy rn
}


void draw_taskbar(void)
{
    fill_rect(0, framebuffer.height - 50, framebuffer.width, 50, 40, 40, 40);
    draw_pixel_buffer(10, framebuffer.height - 50 + 10, superWidth, superHeight, taskbarSuper, superWidth, superHeight);
}


__attribute__((optimize("O2")))
void draw_windows(void)
{
    flood_screen(0x1E, 0x1E, 0x28);   // desktop background

    // Draw Desktop
    draw_pixel_buffer(0, 0, framebuffer.width, framebuffer.height, desktopBackground, desktopWidth, desktopHeight);

    for (uint64_t i = 0; i < desktopItems; i++)
    {
        if (Desktop[i].selected)
        {
            fill_rect(Desktop[i].x - desktop_item_padX, Desktop[i].y - desktop_item_padY,
                        desktop_item_padX * 2 + ICON_SIZE, desktop_item_padY * 2 + ICON_SIZE,
                        120, 120, 120);
        }

        for (uint64_t row = 0; row < 32; row++)
        {
            fast_memcpy32(
                (uint32_t*)((uint64_t)framebuffer.buffer + (Desktop[i].y + row) * framebuffer.pitch + Desktop[i].x * 4),
                Desktop[i].pixels + row * 32,
                32
            );
        }

        char* title = Desktop[i].label;
        uint64_t tx = Desktop[i].x + 5 - desktop_item_padX;
        uint64_t ty = Desktop[i].y + ICON_SIZE + 5;
        while (*title) {
            draw_char(tx, ty, charmap[*title++].rows, 255, 255, 255);
            tx += glyphWidth + 1;
        }
    }

    // Draw Windows
    for (uint64_t zi = 0; zi < num_windows; zi++)
    {
        window_private* win = &windowSlots[zorder[zi]];

        if (!win->assigned)
            continue;

        if (!checkalive(win->owner)) {
            destroy_window(win->id);
            continue;
        }

        draw_titlebar(win, (int64_t)zorder[zi] == focused_window);

        for (uint64_t r = 0; r < win->height; r++)
        {
            int64_t dst_y = win->winy + (int64_t)r;
            if (dst_y < 0 || dst_y >= (int64_t)framebuffer.height)
                continue;

            int64_t left_clip  = win->winx < 0 ? -win->winx : 0;
            int64_t right_edge = win->winx + (int64_t)win->width;
            if (right_edge > (int64_t)framebuffer.width)
                right_edge -= (right_edge - (int64_t)framebuffer.width);
            if (right_edge <= win->winx + left_clip)
                continue;

            uint64_t width = (uint64_t)(right_edge - (win->winx + left_clip));

            uint32_t* dst_row = (uint32_t*)((uint8_t*)framebuffer.buffer + dst_y * framebuffer.pitch);
            uint32_t* dst = dst_row + win->winx + left_clip;

            uint32_t* src_row = win->realbuffer + r * win->width;
            uint32_t* src = src_row + left_clip;

            fast_memcpy32(dst, src, width);
        }
    }

    // Draw taskbar
    draw_taskbar();

    if (super_menu_open)
    {
        fill_rect(0, framebuffer.height - 50 - 350, 400, 350, 100, 100, 100);
    }
}


__attribute__((optimize("O2")))
void draw_mouse(void)
{
    fill_rect(mx, my, 10, 10, 255, 255, 255);
}


// MARK: Mail
void handle_keybind(graphics_interaction* keybind)
{
    if (!(keybind->data.keybind.alt || keybind->data.keybind.ctl || keybind->data.keybind.key ||
    keybind->data.keybind.shl || keybind->data.keybind.shr) && keybind->data.keybind.sup) {
        super_menu_open = !super_menu_open;
    }
}


__attribute__((optimize("O2")))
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
        {
            window_t win;
            bool_t success = create_window(rq->data.create_window.name,
                rq->program, rq->data.create_window.width, rq->data.create_window.height, &win);
            if (!success)
                return;

            response.request = GRPHXRS_WINDOW_CREATED;
            response.program = rq->program;
            response.data.window_created.winData = win;
            msend(rq->program, sizeof(response), (uint8_t*)&response);
            return;
        }

        case GRPHXRQ_WINDOW_DESTROY:
            destroy_window(rq->data.destroy_window.window_id);
            return;

        case GRPHXEV_KEYBIND:
            handle_keybind(rq);
            return;
    }
}


// MARK: Entrypoint
__attribute__((section(".text.start")))
void _start(char* args)
{
    dprintln("FELINE ENTRYPOINT");

    framebuffer.id = create_framebuffer();
    if (!framebuffer.id) {
        println("Unable to Allocate Framebuffer\n");
        exit(1);
    }

    framebuffer.buffer = (uint32_t*)map_framebuffer(framebuffer.id);
    framebuffer.size  = framebuffer_getA(framebuffer.id);
    framebuffer.width = (uint16_t)framebuffer_getB(framebuffer.id);
    framebuffer.height = (uint16_t)framebuffer_getC(framebuffer.id);
    framebuffer.pitch = (uint32_t)framebuffer_getD(framebuffer.id);
    framebuffer.bpp   = (uint8_t)framebuffer_getE(framebuffer.id);

    set_framebuffer(framebuffer.id);
    upt_framebuffer();

    load_desktop_files();
    load_desktop_image();

    dprintln("Window Manager Ready\n");

    while (1) {
        handle_mail();

        process_input();

        // TODO: Only redraw if something changed

        draw_windows();

        draw_mouse();

        upt_framebuffer();

        tdelay(16);
    }
}