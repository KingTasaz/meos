#ifndef TERMINAL_H
#define TERMINAL_H

#define USER_LOAD_ADDR 0x00400000   // user.ld 
#define USER_ARGS_ADDR 0x00500000

#define SCANCODE_BACKSPACE 0x0E

void terminal_init(void);


#endif