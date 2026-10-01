// upt = user process test

#include "../ulib.h"
#include "stdio.h"

char* mystr = "UPT Entry\n";
char* mystr2 = "UPT Exit\n";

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

__attribute__((section(".text.start")))
void _start(char* args)
{
    while (*mystr)
        putc(*mystr++);

    uint64_t graphics = pget_driver("graphics");
    printf("graphics dirver: %x\n\n\n", graphics);

    uint64_t numPrograms = get_number_programs();
    printf("Current Running Programs (%d):\n", numPrograms);
    for (uint64_t i = 0; i < numPrograms+1; i++)
    {
        program_info_t p;
        uint64_t ok = get_program_by_index(i, &p);
        if (!ok)
            continue;
        printf(" - %d   %s (%d)", p.id, p.name, p.priority);
        if (!p.alive)
            printf("( STOPPED )");
        putc('\n');
        //printf(" - %d   %s\n", i, (char*)p);
    }

    printf("\nmalloc() test:\n");
    void* a = malloc(1024);
    void* b = malloc(1024 * 10);
    printf("a: %x    b: %x\n", a, b);
    free(a);
    free(b);

    printf("\nmail test:\n");
    msend((uint64_t)get_process(), 6, (uint8_t*)"Hello");
    char buffer[10];
    uint64_t size = 0;
    while (!size)
        size = mrecv((uint8_t*)buffer);
    buffer[size] = '\0';
    printf("recv: %s\n", buffer);

    printf("\nopening window...\n");
    graphics_interaction rq;
    rq.program = (uint64_t)get_process();
    rq.request = GRPHXRQ_CREATE_WINDOW;
    rq.data.create_window.width = 150;
    rq.data.create_window.height = 150;
    strcpy(rq.data.create_window.name, "UPT Window");
    msend(graphics, sizeof(rq), (uint8_t*)&rq);

    uint8_t mailbuffer[256];
    size = 0;
    while (!size)
        size = mrecv(mailbuffer);

    if (((graphics_interaction*)mailbuffer)->request == GRPHXRS_WINDOW_CREATED)
    {
        window_t handle;
        handle.id = ((graphics_interaction*)mailbuffer)->data.window_created.winData.id;
        handle.vbuffer = ((graphics_interaction*)mailbuffer)->data.window_created.winData.vbuffer;
        handle.size = ((graphics_interaction*)mailbuffer)->data.window_created.winData.size;
        handle.width = ((graphics_interaction*)mailbuffer)->data.window_created.winData.width;
        handle.height = ((graphics_interaction*)mailbuffer)->data.window_created.winData.height;
        fast_memset32(handle.vbuffer, 0xFF00F0FF, handle.size / 4);

        uint64_t cat = fgetFile("/usr/Desktop/bunny.bmp");
        void* buffer = malloc(70000);
        bool_t r = fread(cat, 70000, buffer);

        printf("read result: %d\n", r);

        bmp_header* bmp = buffer;
        img_header* img = (img_header*)((uint64_t)buffer + sizeof(bmp_header));

        printf("FILE: %x, BUFFER: %x\n", cat, buffer);
        printf("MAGIC: %x, OFFSET: %d, SIZE: %d\n", bmp->magic, bmp->offset, bmp->size);
        printf("BPP: %d, COMP: %d\n", img->biBitCount, img->biCompression);
        printf("DIMENSIONS: %dx%d\n", img->biWidth, img->biHeight);

        uint8_t* pixels = (uint8_t*)buffer + bmp->offset;
        uint32_t row_bytes = ((img->biWidth * 3 + 3) & ~3);   // pad to 32 bits

        uint32_t dst_w = handle.width;
        uint32_t dst_h = handle.height;

        uint64_t x_ratio = ((uint64_t)img->biWidth  << 16) / dst_w;
        uint64_t y_ratio = ((uint64_t)img->biHeight << 16) / dst_h;
        
        printf("Scaling %dx%d -> %dx%d\n", img->biWidth, img->biHeight, dst_w, dst_h);

        printf("Reading data...\n");
        for (uint32_t y = 0; y < dst_h; y++)
        {
            uint32_t src_y = (uint32_t)((y * y_ratio) >> 16);
            if (src_y >= (uint32_t)img->biHeight)
                src_y = img->biHeight - 1;

            uint8_t* row = pixels + (uint64_t)(img->biHeight - 1 - src_y) * row_bytes;   // bottom-up
            uint32_t* dst_row = handle.vbuffer + y * handle.width;

            for (uint32_t x = 0; x < dst_w; x++)
            {
                uint32_t src_x = (uint32_t)((x * x_ratio) >> 16);
                if (src_x >= (uint32_t)img->biWidth)
                    src_x = img->biWidth - 1;

                uint8_t B = row[src_x * 3 + 0];
                uint8_t G = row[src_x * 3 + 1];
                uint8_t R = row[src_x * 3 + 2];

                dst_row[x] = (0xFFu << 24) | (R << 16) | (G << 8) | B;
            }
        }

        printf("Window creation successfull.\n");

        size = 0;
        while (!size) {
            tdelay(16);
            size = mrecv(mailbuffer);

            if (size != sizeof(graphics_interaction)) {
                size = 0;
                continue;
            }

            if (((graphics_interaction*)mailbuffer)->request != GRPHXRQ_WINDOW_DESTROY) {
                size = 0;
                continue;
            }

            if (((graphics_interaction*)mailbuffer)->request == GRPHXRQ_WINDOW_DESTROY) {
                rq.request = GRPHXRQ_WINDOW_DESTROY;
                rq.data.destroy_window.window_id = ((graphics_interaction*)mailbuffer)->data.destroy_window.window_id;
                msend(graphics, sizeof(graphics_interaction), (uint8_t*)&rq);
            } else { size = 0; }
        }
    }

    while (*mystr2)
        putc(*mystr2++);

    exit(0);
}