#ifndef KAPI_H
#define KAPI_H

#include "types.h"

// Syscall codes
#define SYS_EXIT        0       // exit program with exit code
#define SYS_PUTC        1       // put a char to the program output
#define SYS_GETCHAR     2       // get a char from keyboard input
#define SYS_DELAY       3       // call the kernel bad-delay function

#define SYS_GRAPHICS    4       // Framebuffer Commands (subcode arg 1)
    #define SYS_GRAPHICS_CFB 0      // Create Framebuffer
    #define SYS_GRAPHICS_MAP 8      // Map Framebuffer
    #define SYS_GRAPHICS_GEa 1      // Get framebuffer size
    #define SYS_GRAPHICS_GEb 2      // Get framebuffer width
    #define SYS_GRAPHICS_GEc 3      // Get framebuffer height
    #define SYS_GRAPHICS_GEd 4      // Get framebuffer pitch
    #define SYS_GRAPHICS_GEe 5      // Get framebuffer bpp
    #define SYS_GRAPHICS_SET 6      // set the current active framebuffer
    #define SYS_GRAPHICS_UPT 7      // update the screen

#define SYS_GETDRIVER   5       // request program pointer to given driver
#define SYS_GETPROGRAM  6       // request program pointer by index
#define SYS_GETNPROG    7       // get the total number of running programs
#define SYS_SBRK        8       // memory requests
#define SYS_MAPPROG     9       // Map given physical page to external program table
#define SYS_SEND        10      // send data to a program
#define SYS_RECV        11      // receieve the oldest piece of mail
#define SYS_GETFILE     12      // return inode_t* if file exists
#define SYS_FREAD       13      // read N bytes from inode_t* into a buffer
#define SYS_GETMOUSE    14      // get current mouse data
#define SYS_DEBUG_PUTC  15
#define SYS_CHECKALIVE  16      // check if a process ID is stull running
#define SYS_GETTICKS    17      // get system tick count (not exactly the mouse accurate)

#define SYS_FILEINSPCT  18      // inspect inode details
    #define SYS_FILEINSPCT_ISFOLDER 0
    #define SYS_FILEINSPCT_CHILDREN 1
    #define SYS_FILEINSPCT_CINDEX   2   // do not use (use syscall 19 instead)
    #define SYS_FILEINSPCT_SIZE     3

#define SYS_FOLDERINDEX 19

#define SYS_SPAWN       20      // spawn a new program (needs cap)
    #define SYS_SPAWN_ABSOLUTE  0   // spawn using an absolute path
    #define SYS_SPAWN_RELATIVE  1   // spawn using a relative path
    #define SYS_SPAWN_INODE     2   // spawn using an inode_t*


// Structs
typedef struct {
    char name[32];
    uint64_t id;
    uint64_t priority;
    bool_t alive;
} program_info_t;

#endif