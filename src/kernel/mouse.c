#include "mouse.h"
#include "kernel.h"

#define MOUSE_PORT   0x60
#define MOUSE_STATUS 0x64
#define MOUSE_ABIT   0x02
#define MOUSE_BBIT   0x01
#define MOUSE_WRITE  0xD4

static uint8_t mouse_cycle = 0;
static int8_t mouse_bytes[3];
static mouse_state_t state = {0};
static uint32_t bound_w, bound_h;

static uint32_t mouse_wait(uint8_t type)
{
    uint32_t timeout = 100;
    uint32_t start = timeout;

    if (type == 0) {
        while (timeout--)
            if ((inb(MOUSE_STATUS) & MOUSE_BBIT) == 1)
                return start - timeout;
    } else {
        while (timeout--)
            if (!((inb(MOUSE_STATUS) & MOUSE_ABIT)))
                return start - timeout;
    }

    return 0;   // 0 = timed out
}

static void mouse_write(uint8_t data)
{
    mouse_wait(1);
    outb(0xD4, MOUSE_STATUS);
    mouse_wait(1);
    outb(data, MOUSE_PORT);
}

static uint8_t mouse_read(void)
{
    mouse_wait(0);
    return inb(MOUSE_PORT);
}

void mouse_init(uint32_t screen_w, uint32_t screen_h)
{
    bound_w = screen_w;
    bound_h = screen_h;
    state.x = screen_w / 2;
    state.y = screen_h / 2;

    // Enable auxiliary device (the mouse)
    dprintf("mouse wait #1: %d\n", mouse_wait(1));
    outb(0xA8, MOUSE_STATUS);

    // Enable IRQ12 in controller
    dprintf("mouse wait #2: %d\n", mouse_wait(1));
    outb(0x20, MOUSE_STATUS);
    dprintf("mouse wait #3: %d\n", mouse_wait(0));
    uint8_t status = inb(MOUSE_PORT) | 2;
    dprintf("mouse wait #4: %d\n", mouse_wait(1));
    outb(0x60, MOUSE_STATUS);
    dprintf("mouse wait #5: %d\n", mouse_wait(1));
    outb(status, MOUSE_PORT);

    // Use default settings
    mouse_write(0xF6);
    mouse_read();

    // Enable packet streaming
    mouse_write(0xF4);
    uint8_t ack = mouse_read();
    dprintf("mouse enable ack: %x\n", ack);   // expect 0xFA

    mouse_cycle = 0;
}

void mouse_irq_handler(byte data)
{
    //if (!(inb(MOUSE_STATUS) & 0x20))
    //    return;
    // TODO: see if moving this to before getting first byte (in idt) fixes garbage issue 

    switch (mouse_cycle)
    {
        case 0:
            // if bit 3 isnt set then resync packets
            if (!(data & 0x08))
                return;
            mouse_bytes[0] = data;
            mouse_cycle = 1;
            break;

        case 1:
            mouse_bytes[1] = data;
            mouse_cycle = 2;
            break;

        case 2:
            mouse_bytes[2] = data;
            mouse_cycle = 0;

            {
                bool_t new_left = mouse_bytes[0] & 0x01;
                state.left_pressed_edge = (!state.left && new_left);
                state.left_edge         = (state.left && !new_left);

                state.left   = new_left;
                state.right  = mouse_bytes[0] & 0x02;
                state.middle = mouse_bytes[0] & 0x04;

                int32_t dx = (int8_t)mouse_bytes[1];
                int32_t dy = (int8_t)mouse_bytes[2];

                state.x += dx;
                state.y -= dy;

                if (state.x < 0) state.x = 0;
                if (state.y < 0) state.y = 0;
                if (state.x >= (int32_t)bound_w) state.x = bound_w - 1;
                if (state.y >= (int32_t)bound_h) state.y = bound_h - 1;
            }
            break;
    }

    //dprintf("MOUSE: %d, %d, %d\n", state.x, state.y, state.left);
}

mouse_state_t get_mouse_state(void)
{
    mouse_state_t ret = state;
    state.left_pressed_edge = false;
    state.left_edge = false;
    return ret;
}