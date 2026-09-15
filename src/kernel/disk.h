#ifndef DISK_H
#define DISK_H

#include "types.h"

#define sectorWordCount 256
#define sectorByteCount 512

// Structs
typedef struct filesystem_superblock_t {
    uint64_t magic;             // magic numbers to determine if a filesystem already exists
    uint64_t version;           // space for versioning should i decide to do that

    uint64_t total_sectors;     // total free sectors

    uint64_t inode_start;       // start sector of inode table
    uint64_t inode_count;       // total number of inodes
    uint64_t inode_max;         // maximum number of inodes

    uint64_t bitmap_start;      // start sector of allocation bitmap
    uint64_t bitmap_sectors;    // number of sectors taken by allocation bitmap

    uint64_t data_start;        // start sector of file data
} filesystem_superblock_t;


typedef struct inode_t {
    uint64_t temp;      // not sure what inodes need rn
} inode_t;


// Variables
extern bool_t filesystem_found_onBoot;


// Disk Functions
uint64_t disk_size(void);
bool_t read_disk(uint64_t sector, uint8_t sectors, void* buffer);
bool_t write_disk(uint64_t sector, uint8_t sectors, void* data);
void disk_init(void);

uint64_t alloc_sector(void);
void free_sector(uint64_t sector);

// Disk Assembly Functions
extern void outb(uint8_t data, uint16_t pin);
extern void outw(uint16_t data, uint16_t pin);
extern uint16_t inw(uint16_t pin);
extern uint8_t inb(uint16_t pin);

#endif
