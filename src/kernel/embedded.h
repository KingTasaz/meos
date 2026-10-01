#ifndef EMBEDDED_H
#define EMBEDDED_H

#include "types.h"
#include "disk.h"

// BINARIES
extern uint64_t _binary_meow_bin_start[];
extern uint64_t _binary_meow_bin_end[];

extern uint64_t _binary_upt_bin_start[];
extern uint64_t _binary_upt_bin_end[];

extern uint64_t _binary_feline_bin_start[];
extern uint64_t _binary_feline_bin_end[];

// REGULAR FILES
extern uint64_t _binary_cat_bmp_start[];
extern uint64_t _binary_cat_bmp_end[];
extern uint64_t _binary_bunny_bmp_start[];
extern uint64_t _binary_bunny_bmp_end[];
extern uint64_t _binary_img_mico_bmp_start[];
extern uint64_t _binary_img_mico_bmp_end[];
extern uint64_t _binary_andrewguh_bmp_start[];  // i think i moved this out of embed_staging so check
extern uint64_t _binary_andrewguh_bmp_end[];    // before attempting to use it again
extern uint64_t _binary_kittysmall_bmp_start[];
extern uint64_t _binary_kittysmall_bmp_end[];
extern uint64_t _binary_super_bmp_start[];
extern uint64_t _binary_super_bmp_end[];

typedef struct {
    const char* path;
    const char name[INODE_MAX_NAMESZ];
    uint64_t* start;
    uint64_t* end;
    uint64_t flags;
} embedded_file_t;

static embedded_file_t embedded_files[] = {
    { "bin", "meow",          _binary_meow_bin_start, _binary_meow_bin_end, INODE_FLAG_EXECUTABLE },
    {"bin", "upt", _binary_upt_bin_start, _binary_upt_bin_end, INODE_FLAG_EXECUTABLE},
    {"drv", "feline.msd", _binary_feline_bin_start, _binary_feline_bin_end, INODE_FLAG_EXECUTABLE | INODE_FLAG_RESTRICTED},
    { "usr/Desktop", "cat.bmp", _binary_cat_bmp_start, _binary_cat_bmp_end, 0 },
    { "usr/Desktop", "bunny.bmp", _binary_bunny_bmp_start, _binary_bunny_bmp_end, 0 },
    {"/sys/icons", "img.mico", _binary_img_mico_bmp_start, _binary_img_mico_bmp_end, 0},
    {"/usr/config", "home.bmp", _binary_kittysmall_bmp_start, _binary_kittysmall_bmp_end, 0},
    {"/usr/config", "super.bmp", _binary_super_bmp_start, _binary_super_bmp_end, 0}
};





#endif