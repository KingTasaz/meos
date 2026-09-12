#include "types.h"
#include "kernel.h"     // IWYU pragma: keep


#define KEYBOARD_BUFFER_SIZE 256

char keyboard_buffer[KEYBOARD_BUFFER_SIZE];
uint8_t keyboard_read = 0;
uint8_t keyboard_write = 0;


char getchar(void)
{
    while (keyboard_read == keyboard_write)
        asm volatile ("hlt");

    char c = keyboard_buffer[keyboard_read++];
    keyboard_read %= KEYBOARD_BUFFER_SIZE;

    return c;
}


char scancode_to_ascii(byte scancode)
{
    switch (scancode)
    {
        //   0x01: escape
        case 0x02: return '1';
        case 0x03: return '2';
        case 0x04: return '3';
        case 0x05: return '4';
        case 0x06: return '5';
        case 0x07: return '6';
        case 0x08: return '7';
        case 0x09: return '8';
        case 0x0A: return '9';
        case 0x0B: return '0';
        case 0x0C: return '-';
        case 0x0D: return '=';
        //   0x0E: backspace

        case 0x10: return 'q';
        case 0x11: return 'w';
        case 0x12: return 'e';
        case 0x13: return 'r';
        case 0x14: return 't';
        case 0x15: return 'y';
        case 0x16: return 'u';
        case 0x17: return 'i';
        case 0x18: return 'o';
        case 0x19: return 'p';
        case 0x1A: return '[';
        case 0x1B: return ']';
        //   0x1C: enter key

        case 0x1E: return 'a';
        case 0x1F: return 's';
        case 0x20: return 'd';
        case 0x21: return 'f';
        case 0x22: return 'g';
        case 0x23: return 'h';
        case 0x24: return 'j';
        case 0x25: return 'k';
        case 0x26: return 'l';
        case 0x27: return ';';
        case 0x28: return '\'';
        case 0x29: return '`';

        case 0x2B: return '\\';
        case 0x2C: return 'z';
        case 0x2D: return 'x';
        case 0x2E: return 'c';
        case 0x2F: return 'v';
        case 0x30: return 'b';
        case 0x31: return 'n';
        case 0x32: return 'm';
        case 0x33: return ',';
        case 0x34: return '.';
        case 0x35: return '/';
        
        case 0x39: return ' ';
    }

    printf("Unknown Scancode: %x ", scancode);
    return 0;
}


void keyboard_IRQ_handler(byte scancode)
{
    if (scancode & 0x80)
        return; // only want key DOWN

    if ((keyboard_write + 1) % KEYBOARD_BUFFER_SIZE == keyboard_read)
        return; // stop accepting keyboard input after buffer reaches max size

    char key = scancode_to_ascii(scancode);
    keyboard_buffer[keyboard_write++] = key;
    keyboard_write %= KEYBOARD_BUFFER_SIZE;
}