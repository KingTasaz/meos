#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "types.h"

#define KEY_BACKSPACE   0x08
#define KEY_RETURN      0x0A
#define KEY_ESCAPE      0x1B

#define SCANCODE_SHIFT  0x2A
#define SCANCODE_SHIFTR 0x36
#define SCANCODE_CTRL   0x1D
#define SCANCODE_SUPER  0x5B
#define SCANCODE_ALT    0x38


bool_t isnum(char ascii);

bool_t isalpha(char ascii);

bool_t isalnum(char ascii);

bool_t isprintable(char ascii);

// Gets the next pressed keyboard character.
// Halts until one is pressed.
char kgetchar(void);

// Clear character buffer
void clearchar(void);

#endif