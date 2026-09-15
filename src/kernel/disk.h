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
    uint64_t inode_sectors;     // total number of inode sectors

    uint64_t bitmap_start;      // start sector of allocation bitmap
    uint64_t bitmap_sectors;    // number of sectors taken by allocation bitmap

    uint64_t data_start;        // start sector of file data
} filesystem_superblock_t;


#define INODE_MAX_DIRECT  10            // max number of direct sector pointers
#define INODE_MAX_INDRCT  64            // max number of indirect pointers in an indirection block
#define INODE_MAX_NAMESZ  64            // max name length

#define INODE_FLAG_FOLDER      (1 << 0)      // whether to treat sectors as raw data or inode lists
#define INODE_FLAG_INDIR1      (1 << 1)      // access excess sectors through indirection level 1
#define INODE_FLAG_INDIR2      (1 << 2)      // access excess sectors through indirection level 2
#define INODE_FLAG_INDIR3      (1 << 3)      // access excess sectors through indirection level 3
#define INODE_FLAG_ISOPEN      (1 << 4)      // whether the file is currently open in a program (file-exclusive)
#define INODE_FLAG_LOCKED      (1 << 5)      // locked files are read only by the user          (file-exclusive)
                                             // locked folders cannot be deleted                (folder-exclusive)
#define INODE_FLAG_RESTRICTED  (1 << 6)      // restricted inodes cannot be accessed by user (at all)
#define INODE_FLAG_EXECUTABLE  (1 << 7)      // allows the file to be executed as a binary      (user-modifiable)

typedef struct inode_t {
    uint64_t size;                          // total size of the file
    uint64_t flags;                         // flags
    uint64_t direct[INODE_MAX_DIRECT];      // list of sectors
    uint64_t indirect;                      // indirection pointer
    uint64_t created;                       // time of creation
    uint64_t modified;                      // time of last write   OR number of inodes in folder
    struct inode_t* parent;                        // parent inode
    char name[INODE_MAX_NAMESZ];            // entry name
} inode_t;
#define INODE_MAXSIZE_INDIR0 (INODE_MAX_DIRECT * sectorByteCount)

typedef struct {
    uint64_t pointers[INODE_MAX_INDRCT];
} indirect_block_t;

#define INODE_MAXSIZE_INDIR1 (INODE_MAXSIZE_INDIR0 + INODE_MAX_INDRCT * sectorByteCount)
#define INODE_MAXSIZE_INDIR2 (INODE_MAXSIZE_INDIR0 + INODE_MAX_INDRCT * INODE_MAX_INDRCT * sectorByteCount)
#define INODE_MAXSIZE_INDIR3 (INODE_MAXSIZE_INDIR0 + INODE_MAX_INDRCT * INODE_MAX_INDRCT * INODE_MAX_INDRCT * sectorByteCount)
#define INODE_MAX_SIZE INODE_MAXSIZE_INDIR3 // currently 128mb

// Variables
extern bool_t filesystem_found_onBoot;


// Disk Functions
uint64_t disk_size(void);
bool_t read_disk(uint64_t sector, uint8_t sectors, void* buffer);
bool_t write_disk(uint64_t sector, uint8_t sectors, void* data);
void disk_init(void);

uint64_t alloc_sector(void);
void free_sector(uint64_t sector);

void inode_saveRoot();
void inode_loadRoot();
inode_t* inode_create(char* name);
void inode_create_noalloc(inode_t* inode, char* name);
void inode_setFlag(inode_t* inode, uint64_t flags, bool_t set);
static inline bool_t inode_getFlags(inode_t* inode, uint64_t flags) { return (inode->flags & flags) > 0; }
bool_t inode_read(inode_t* inode, uint64_t offset, uint64_t size, void* buffer);
bool_t inode_write(inode_t* inode, uint64_t offset, uint64_t size, void* data);
void inode_setParent(inode_t* inode, inode_t* parent);
void inode_updateParent(inode_t* inode);

// Create a new file on the disk given an absolute path  
// Use a path of "/" to make a file on the root directory  
// This returns a temporary `inode_t` handle to set a parent but then should be freed
//
// In order to turn a file into a folder, set the INODE_FLAG_FOLDER flag immediately after creation
inode_t* create_new_file(char* path, char* name);

// Create a new file on the disk given a root inode and a subpath  
// Note: the passed inode is not necessarily the inode which will recieve the new file
inode_t* create_new_file_in_inode(inode_t* inode, char* relpath, char* name);


// Disk Assembly Functions
extern void outb(uint8_t data, uint16_t pin);
extern void outw(uint16_t data, uint16_t pin);
extern uint16_t inw(uint16_t pin);
extern uint8_t inb(uint16_t pin);

#endif
