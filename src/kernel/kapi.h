#ifndef KAPI_H
#define KAPI_H

// Syscall codes
#define SYS_EXIT        0       // exit program with exit code
#define SYS_PUTC        1       // put a char to the program output
#define SYS_GETCHAR     2       // get a char from keyboard input
#define SYS_DELAY       3       // call the kernel bad-delay function

#define SYS_GRAPHICS    4       // Framebuffer Commands (subcode arg 1)
    #define SYS_GRAPHICS_CFB 0      // Create Framebuffer

#endif