#ifndef MOUSE_H
#define MOUSE_H

#include "types.h"

typedef struct {
    int32_t x, y;           // absolute screen position
    bool_t left, right, middle;
    bool_t left_edge;       // lmb up event
    bool_t left_pressed_edge; // lmb down event
} mouse_state_t;

void mouse_init(uint32_t screen_w, uint32_t screen_h);
void mouse_irq_handler(byte data);   // IRQ12 ISR
mouse_state_t get_mouse_state(void);

#endif