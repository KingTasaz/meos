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

#define INODE_FLAG_FOLDER      (1 << 0)      // whether to treat sectors as raw data or inode_handle lists
#define INODE_FLAG_INDIR1      (1 << 1)      // unused
#define INODE_FLAG_INDIR2      (1 << 2)      // unused
#define INODE_FLAG_INDIR3      (1 << 3)      // unused
#define INODE_FLAG_ISOPEN      (1 << 4)      // whether the file is currently open in a program             (file-exclusive)
#define INODE_FLAG_READONLY    (1 << 5)      // files cannot be written to and folders cannot be deleted
#define INODE_FLAG_RESTRICTED  (1 << 6)      // restricted inodes cannot be accessed by user (at all)
#define INODE_FLAG_EXECUTABLE  (1 << 7)      // allows the file to be executed as a binary                  (user-modifiable)

typedef struct inode_t {
    uint64_t size;                          // total size of the file
    uint64_t flags;                         // flags
    uint64_t direct[INODE_MAX_DIRECT];      // list of sectors
    uint64_t indirect0;                     // indirection pointer
    uint64_t indirect1;
    uint64_t indirect2;
    uint64_t created;                       // time of creation
    uint64_t modified;                      // time of last write   OR number of inodes in folder
    uint64_t index;                         // this inode's index in the inode table
} inode_t;

typedef struct {
    uint64_t pointers[INODE_MAX_INDRCT];    // 64
} indirect_block_t;

typedef struct inode_handle_t {
    char name[INODE_MAX_NAMESZ];            // entry name
    uint64_t index;                         // inode's index in the inode table
} inode_handle_t;

#define INODE_MAXSIZE_INDIR0 (INODE_MAX_DIRECT * sectorByteCount)
#define INODE_MAXSIZE_INDIR1 (INODE_MAXSIZE_INDIR0 + INODE_MAX_INDRCT * sectorByteCount)
#define INODE_MAXSIZE_INDIR2 (INODE_MAXSIZE_INDIR1 + INODE_MAX_INDRCT * INODE_MAX_INDRCT * sectorByteCount)
#define INODE_MAXSIZE_INDIR3 (INODE_MAXSIZE_INDIR2 + INODE_MAX_INDRCT * INODE_MAX_INDRCT * INODE_MAX_INDRCT * sectorByteCount)
#define INODE_MAX_SIZE INODE_MAXSIZE_INDIR3 // currently 130mb

// Variables
extern bool_t filesystem_found_onBoot;


// Disk Functions
uint64_t disk_size(void);
bool_t read_disk(uint64_t sector, uint8_t sectors, void* buffer);
bool_t write_disk(uint64_t sector, uint8_t sectors, void* data);
void disk_init(void);

uint64_t alloc_sector(void);
void free_sector(uint64_t sector);

void inode_saveRoot(void);
void inode_loadRoot(void);
inode_handle_t* inode_create(const char* name);
void inode_setFlag(inode_t* inode, uint64_t flags, bool_t set);
static inline bool_t inode_getFlags(inode_t* inode, uint64_t flags) { return (inode->flags & flags) > 0; }
bool_t inode_read(inode_t* inode, uint64_t offset, uint64_t size, void* buffer);
bool_t inode_write(inode_t* inode, uint64_t offset, uint64_t size, void* data);

// Create a new file on the disk given an absolute path  
// Optionally pass in a parent for a relative directory, otherwise starts at root (/)  
// This returns an `inode_t` pointer to within the filesystem's inode table
//
// In order to turn a file into a folder, set the INODE_FLAG_FOLDER flag immediately after creation
inode_t* create_new_file(const char* path, const char* name, inode_t* parent);
static inline inode_t* create_new_file_with_flags(const char* path, const char* name, inode_t* parent, uint64_t flags);

// Get a handle to any file or folder from an absolute or relative path  
inode_t* get_file(inode_t* parent, char* path);

// Get a handle to any file or folder using an index in its children  
// Optionally, pass in a buffer to get the indexed file's name
inode_t* get_file_from_index(inode_t* parent, uint64_t index, char* name_buffer);


// Disk Assembly Functions
extern void outb(uint8_t data, uint16_t pin);
extern void outw(uint16_t data, uint16_t pin);
extern uint16_t inw(uint16_t pin);
extern uint8_t inb(uint16_t pin);


static inline void insw(uint16_t port, void* addr, uint32_t count) {
    asm volatile ("rep insw" : "+D"(addr), "+c"(count) : "d"(port) : "memory");
}
static inline void outsw(uint16_t port, void* addr, uint32_t count) {
    asm volatile ("rep outsw" : "+S"(addr), "+c"(count) : "d"(port) : "memory");
}


// ELF Functionality
typedef struct {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} elf64_header_t;

#endif
