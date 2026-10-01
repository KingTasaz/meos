#include "types.h"
#include "kernel.h"
#include "keyboard.h"
#include "graphics.h"
#include "scheduler.h"


typedef struct graphics_interaction {
    uint64_t program;
    uint64_t request;
    union data {
        struct keybind {
            bool_t shl, shr, ctl, alt, sup;
            char key;
        } keybind;
    } data;
} graphics_interaction;


#define KEYBOARD_BUFFER_SIZE 256

volatile char keyboard_buffer[KEYBOARD_BUFFER_SIZE];
volatile uint8_t keyboard_read = 0;
volatile uint8_t keyboard_write = 0;
static bool_t extended = false; // some keys are more than one scancode apparently

volatile bool_t shift = false;
volatile bool_t shiftr = false;
volatile bool_t ctrl = false;
volatile bool_t super = false;
volatile bool_t alt = false;

static volatile bool_t super_alone = false;
volatile bool_t command_registered = false;
volatile graphics_interaction keybind = {0};


char kgetchar(void)
{
    while (keyboard_read == keyboard_write)
        asm volatile ("hlt");   // be prepared if this ends up halting ALL processes and not just the caller

    char c = keyboard_buffer[keyboard_read++];
    keyboard_read %= KEYBOARD_BUFFER_SIZE;

    return c;
}

void clearchar(void)
{
    keyboard_read = keyboard_write;
}

bool_t isnum(char ascii) {
    return (ascii >= 48 && ascii <= 57);
}

bool_t isalpha(char ascii) {
    return (ascii >= 65 && ascii <= 90) || (ascii >= 97 && ascii <= 122);
}

bool_t isalnum(char ascii) {
    return isnum(ascii) || isalpha(ascii);
}

bool_t isprintable(char ascii) {
    return (ascii >= 32 && ascii <= 126);
}

static inline bool_t islowercase(char ascii) {
    return (ascii >= 97 && ascii <= 122);
}

static char k(char c) {
    if ((shift || shiftr) && islowercase(c))
        return c - 32;
    return c;
}

char scancode_to_ascii(byte scancode)
{
    switch (scancode)
    {
        case 0x01: return 0x1B;     //   0x01: escape
        case 0x02: return k('1');
        case 0x03: return k('2');
        case 0x04: return k('3');
        case 0x05: return k('4');
        case 0x06: return k('5');
        case 0x07: return k('6');
        case 0x08: return k('7');
        case 0x09: return k('8');
        case 0x0A: return k('9');
        case 0x0B: return k('0');
        case 0x0C: return k('-');
        case 0x0D: return k('=');
        case 0x0E: return 0x08;     //   0x0E: backspace

        case 0x10: return k('q');
        case 0x11: return k('w');
        case 0x12: return k('e');
        case 0x13: return k('r');
        case 0x14: return k('t');
        case 0x15: return k('y');
        case 0x16: return k('u');
        case 0x17: return k('i');
        case 0x18: return k('o');
        case 0x19: return k('p');
        case 0x1A: return k('[');
        case 0x1B: return k(']');
        case 0x1C: return 0x0A;     //   0x1C: enter key

        case 0x1E: return k('a');
        case 0x1F: return k('s');
        case 0x20: return k('d');
        case 0x21: return k('f');
        case 0x22: return k('g');
        case 0x23: return k('h');
        case 0x24: return k('j');
        case 0x25: return k('k');
        case 0x26: return k('l');
        case 0x27: return k(';');
        case 0x28: return k('\'');
        case 0x29: return k('`');

        case 0x2B: return k('\\');
        case 0x2C: return k('z');
        case 0x2D: return k('x');
        case 0x2E: return k('c');
        case 0x2F: return k('v');
        case 0x30: return k('b');
        case 0x31: return k('n');
        case 0x32: return k('m');
        case 0x33: return k(',');
        case 0x34: return k('.');
        case 0x35: return k('/');
        
        case 0x39: return ' ';
    }

    //printf("Unknown Scancode: %x ", scancode);
    return 0;
}


void keyboard_IRQ_handler(byte scancode)
{
    if (scancode == 0xE0) {
        extended = true;
        return;
    }
    bool_t was_extended = extended;
    extended = false;

    //dprintf("sc=%x\n", scancode);
    char key = scancode_to_ascii(scancode);

    // Shift
    if (scancode == SCANCODE_SHIFT) {
        shift = true;
        command_registered = false;
        return;
    } if ((scancode & ~0x80) == SCANCODE_SHIFT) {
        shift = false;
        return;
    }

    // ShiftR
    if (scancode == SCANCODE_SHIFTR) {
        shiftr = true;
        command_registered = false;
        return;
    } if ((scancode & ~0x80) == SCANCODE_SHIFTR) {
        shiftr = false;
        return;
    }

    // CTRL
    if (scancode == SCANCODE_CTRL) {
        ctrl = true;
        command_registered = false;
        return;
    } if ((scancode & ~0x80) == SCANCODE_CTRL) {
        ctrl = false;
        return;
    }

    // SUPER
    if (scancode == SCANCODE_SUPER) {
        super = true;
        command_registered = false;

        if (!(shift | shiftr | alt | ctrl)) {
            super_alone = true;
        }

        return;
    } else if ((scancode & ~0x80) == SCANCODE_SUPER) {
        super = false;

        if (super_alone)
        {
            keybind.request = 6;
            keybind.data.keybind.alt = false;
            keybind.data.keybind.shl = false;
            keybind.data.keybind.shr = false;
            keybind.data.keybind.ctl = false;
            keybind.data.keybind.sup = true;
            keybind.data.keybind.key = 0;
            syscall_sub_sendmail(get_driver("graphics"), sizeof(graphics_interaction), (uint8_t*)&keybind);
        }

        return;
    } else {
        super_alone = false;
    }

    // ALT
    if (scancode == SCANCODE_ALT) {
        alt = true;
        command_registered = false;
        return;
    } if ((scancode & ~0x80) == SCANCODE_ALT) {
        alt = false;
        return;
    }

    // Keybinds
    if (key == '1' && ctrl && super) {
        set_current_screen(0);
        command_registered = true;
        return;
    }
    if (key == '2' && ctrl && super) {
        set_current_screen(1);
        command_registered = true;
        return;
    }


    if (scancode & 0x80 || ctrl || super || alt)
        return; // only want key DOWN

    if ((keyboard_write + 1) % KEYBOARD_BUFFER_SIZE == keyboard_read)
        return; // stop accepting keyboard input after buffer reaches max size

    keyboard_buffer[keyboard_write++] = key;
    keyboard_write %= KEYBOARD_BUFFER_SIZE;
}