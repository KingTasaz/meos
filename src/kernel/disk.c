#include "disk.h"

#include "kernel.h"
#include "types.h"
#include "memory.h"


// Drive Communication
#define ATA_DATA       0x1F0
#define ATA_ERROR      0x1F1
#define ATA_SECCOUNT0  0x1F2
#define ATA_LBA0       0x1F3
#define ATA_LBA1       0x1F4
#define ATA_LBA2       0x1F5
#define ATA_HDDEVSEL   0x1F6
#define ATA_STATUS     0x1F7
#define ATA_COMMAND    0x1F7

#define ATA_CMD_IDENTIFY 0xEC
#define ATA_CMD_READRTRY 0x20
#define ATA_CMD_WRITE    0x30
#define ATA_CMD_CACHE_FLUSH 0xE7


// Filesystem
#define KERNEL_RESERVED_SECTORS 256     // first 256 sectors will be reserved for the kernel (for what? idk)
static const uint64_t magicNumbers = 0xFFFFDEADBEEFFDAF;

bool_t filesystem_found_onBoot = false;
uint16_t fileRootBuffer[256];
filesystem_superblock_t* fileRoot = (filesystem_superblock_t*)fileRootBuffer;
uint8_t* bitmap;
inode_t* rootdir;

bool_t _immediatelySaveRootOnFileCreation = true;

#define INODE_MAX 256

// Functions
static void diskError(char* msg)
{
    set_text_colour(0x04);
    printf("DISK ERROR: %s\n", msg);
    halt();
}

// MARK: BITMAP
static inline void bitmap_set(uint64_t sector) {
    bitmap[sector / 8] |= (1 << (sector % 8));
}

static inline void bitmap_clear(uint64_t sector) {
    bitmap[sector / 8] &= ~(1 << (sector % 8));
}

static inline uint8_t bitmap_get(uint64_t sector) {
    return bitmap[sector / 8] & (1 << (sector % 8));
}

// set all the regions from start to end (inclusive) to 1 or 0  
// note that this function does NOT automatically write back to disk
static void bitmap_setRegion(uint64_t start, uint64_t end, uint8_t set)
{
    for (uint64_t sector = start; sector <= end; sector++)
    {
        if (set)
            bitmap_set(sector);
        else
            bitmap_clear(sector);
    }
    return;


    void (*func)(uint64_t sector) = set ? bitmap_set : bitmap_clear;
    uint8_t fill = set ? 0xFF : 0x00;

    uint64_t start_aligned = ((start + 7) / 8) * 8;
    uint64_t end_aligned = end - end % 8;

    for (uint64_t i = start; i <= start_aligned; i++)
        func(i);

    for (uint64_t i = start_aligned; i < end_aligned; i += 8)
        bitmap[i / 8] = fill;

    for (uint64_t i = end_aligned; i <= end; i++)
        func(i);
}

static inline void bitmap_save() {
    bool_t result = write_disk(fileRoot->bitmap_start, fileRoot->bitmap_sectors, bitmap);
}


// MARK: ALLOCATION
uint64_t alloc_sector(void)
{
    // TODO: implement the same optimizatinos that i wrote out for alloc_page()

    for (int i = fileRoot->data_start; i < fileRoot->total_sectors; i++) {
        if (!bitmap_get(i)) {
            bitmap_set(i);
            bitmap_save();
            return i;
        }
    }

    return 0;
}

void free_sector(uint64_t sector)
{
    bitmap_clear(sector);
    bitmap_save();
}


// MARK: DISK UTILS
uint64_t disk_size(void)
{
    outb(0xA0, ATA_HDDEVSEL);

    outb(0, ATA_SECCOUNT0);
    outb(0, ATA_LBA0);
    outb(0, ATA_LBA1);
    outb(0, ATA_LBA2);

    outb(ATA_CMD_IDENTIFY, ATA_COMMAND);

    uint16_t identify[sectorWordCount];
    for (int i = 0; i < sectorWordCount; i++)
        identify[i] = inw(ATA_DATA);

    uint32_t sectors = ((uint32_t)identify[61] << 16) | identify[60];
    uint64_t disk_space = (uint64_t)sectors * sectorByteCount;

    return disk_space;
}

bool_t read_disk(uint64_t sector, uint8_t sectors, void* buffer)
{
    // Select sector
    outb(0xE0 | ((sector >> 24) & 0x0F), ATA_HDDEVSEL);
    outb(sectors, ATA_SECCOUNT0);
    outb((uint8_t)(sector >> 0),  ATA_LBA0);
    outb((uint8_t)(sector >> 8),  ATA_LBA1);
    outb((uint8_t)(sector >> 16), ATA_LBA2);

    // Prepare Read
    outb(ATA_CMD_READRTRY, ATA_COMMAND);

    uint8_t status;

    for (uint64_t sector_i = 0; sector_i < sectors; sector_i++)
    {
        do {
            status = inb(ATA_STATUS);
        } while (status & 0x80);

        if (status & 0x01)
            return 1;

        if (!(status & 0x08))
            return 1;

        uint16_t* _buffer = (uint16_t*)buffer + sector_i * sectorWordCount;

        for (uint64_t w = 0; w < sectorWordCount; w++)
            _buffer[w] = inw(ATA_DATA);
    }

    return 0;
}

bool_t write_disk(uint64_t sector, uint8_t sectors, void* data)
{
    // Select sector
    outb(0xE0 | ((sector >> 24) & 0x0F), ATA_HDDEVSEL);
    outb(sectors, ATA_SECCOUNT0);
    outb((uint8_t)(sector >> 0),  ATA_LBA0);
    outb((uint8_t)(sector >> 8),  ATA_LBA1);
    outb((uint8_t)(sector >> 16), ATA_LBA2);

    // Prepare Write
    outb(ATA_CMD_WRITE, ATA_COMMAND);

    uint8_t status;

    for (uint64_t sector_i = 0; sector_i < sectors; sector_i++)
    {
        do {
            status = inb(ATA_STATUS);
        } while (status & 0x80);

        if (status & 0x01)
            return 1;

        if (!(status & 0x08))
            return 1;

        uint16_t* buffer = (uint16_t*)data + sector_i * sectorWordCount;

        for (uint64_t w = 0; w < sectorWordCount; w++)
            outw(buffer[w], ATA_DATA);
    }

    outb(ATA_CMD_CACHE_FLUSH, ATA_COMMAND);

    do {
        status = inb(ATA_STATUS);
    } while (status & 0x80);

    if (status & 0x01)
        return 1;

    return 0;
}


void disk_init(void)
{
    printf("\nInitializing Disk...\n");

    read_disk(KERNEL_RESERVED_SECTORS, 1, fileRootBuffer);
    printf("root magic: %x\n", fileRoot->magic);
    bool_t filesystem_detected = fileRoot->magic == magicNumbers;

    if (!filesystem_detected)
    {
        printf("FILESYSTEM NOT FOUND\n");
        printf("Formatting drive for PURFS... ");

        // Set up FileRoot
        uint64_t sectorCount = disk_size() / sectorByteCount;
        uint64_t inode_sectors = (INODE_MAX * sizeof(inode_t) + sizeof(inode_t) - 1) / sectorByteCount;
        uint64_t bitmap_bytes = (sectorCount + 7) / 8;  // each byte can represent 8 sectors at once
        uint64_t bitmap_sectors = (bitmap_bytes + sectorByteCount - 1) / sectorByteCount;
        
        fileRoot->magic = magicNumbers;
        fileRoot->version = 0;      // always 0
        
        fileRoot->total_sectors = sectorCount;
        
        fileRoot->inode_start = KERNEL_RESERVED_SECTORS + 1;
        fileRoot->inode_count = 0;
        fileRoot->inode_max = INODE_MAX;
        fileRoot->inode_sectors = inode_sectors;

        fileRoot->bitmap_start = KERNEL_RESERVED_SECTORS + 1 + inode_sectors;
        fileRoot->bitmap_sectors = bitmap_sectors;  // each sector gets a bit so i can use total_sectors and
                                                    // data_start as upper and lower bounds for allowed access

        fileRoot->data_start = KERNEL_RESERVED_SECTORS + 1 + inode_sectors + bitmap_sectors;

        printf("Formatted.\n");
    }
    else {
        printf("Filesystem detected\n");
    }

    // Load Bitmap + root directory
    bitmap = (uint8_t*)kmalloc(fileRoot->bitmap_sectors * sectorByteCount);
    if (!bitmap)
        diskError("Unable to allocate bitmap in memory");

    rootdir = kmalloc(fileRoot->inode_sectors * sectorByteCount);
    if (!rootdir)
        diskError("Unable to allocate root directory in memory");

    if (!filesystem_detected) {
        bitmap_setRegion(0, fileRoot->data_start - 1, true);
        bitmap_save();
        memset((char*)rootdir, 0x00, fileRoot->inode_max * sizeof(inode_t));

        printf("Creating Root Directory...\n");
        _immediatelySaveRootOnFileCreation = false;
        create_new_file("/", "test");
        _immediatelySaveRootOnFileCreation = true;

        inode_saveRoot();
    } else {
        read_disk(fileRoot->bitmap_start, fileRoot->bitmap_sectors, bitmap);
        inode_loadRoot();
    }

    // Print Data
    printf("Root Mounted\n");
    printf("- Inodes: sector: %d, nodes %d / %d\n", fileRoot->inode_start, fileRoot->inode_count, fileRoot->inode_max);
    printf("- Bitmap 0-7: %x,  248-255: %x,  256-263: %x, 264-271: %x\n", bitmap[0], bitmap[31], bitmap[32], bitmap[33]);
    printf("- Data Start: %d\n\n", fileRoot->data_start);

    printf("Root Directory (%d inodes):\n", fileRoot->inode_count);
    for (uint64_t i = 0; i < fileRoot->inode_count; i++)
    {
        inode_t inode = rootdir[i];
        printf("- inode: %s    %d bytes\n", inode.name, inode.size);
    }
}



// MARK: INODES
void inode_saveRoot()
{
    bool_t result = write_disk(fileRoot->inode_start, (uint8_t)fileRoot->inode_sectors, (void*)rootdir);
    write_disk(KERNEL_RESERVED_SECTORS, 1, fileRootBuffer);
}

void inode_loadRoot()
{
    bool_t result = read_disk(fileRoot->inode_start, (uint8_t)fileRoot->inode_sectors, (void*)rootdir);
}


inode_t* inode_create(char* name)
{
    if (!name | !*name)
        return NULL;             // inodes must have a name


    inode_t* inode = kmalloc(sizeof(inode_t));

    memset((char*)inode, 0, sizeof(inode_t));

    for (int c = 0; c < INODE_MAX_NAMESZ; c++)
    {
        if (!name[c])
            break;

        inode->name[c] = name[c];
    }

    return inode;
}

void inode_create_noalloc(inode_t* inode, char* name)
{
    if (!name | !*name || !inode)
        return;             // inodes must have a name

    memset((char*)inode, 0, sizeof(inode_t));

    for (int c = 0; c < INODE_MAX_NAMESZ; c++)
    {
        if (!name[c])
            break;

        inode->name[c] = name[c];
    }
}


void inode_setFlag(inode_t* inode, uint64_t flags, bool_t set)
{
    if (set)
        inode->flags |= flags;
    else
        inode->flags &= ~flags;
}


bool_t inode_read(inode_t* inode, uint64_t offset, uint64_t size, void* buffer)
{
    if ((offset < 0) || (offset + size > inode->size))
        return 1;

    if (inode_getFlags(inode, INODE_FLAG_INDIR1 | INODE_FLAG_INDIR2 | INODE_FLAG_INDIR3))
        return 1;

    uint64_t sectors = (size + sectorByteCount - 1) / sectorByteCount;

    uint64_t start_sector = offset / sectorByteCount;
    uint64_t first_sector_offset = offset % sectorByteCount;

    uint64_t end_sector = start_sector + sectors - 1;
    uint64_t end_sector_offset = size % sectorByteCount;

    bool_t result = 0;

    for (uint64_t i = start_sector; i < start_sector + sectors; i++)
    {
        uint64_t sector = inode->direct[i];

        uint64_t bufferWallLeft = 0;
        uint64_t bufferWallRight = sectorByteCount;

        if (i == start_sector)
            bufferWallLeft = first_sector_offset;

        if (i == end_sector)
            bufferWallRight = end_sector_offset;

        if (bufferWallLeft || (bufferWallRight != sectorByteCount))
        {
            uint8_t readBuffer[sectorByteCount];
            result = read_disk(sector, 1, readBuffer);
            for (uint64_t j = 0; j < bufferWallRight - bufferWallLeft; j++)
                ((uint8_t*)buffer)[i * sectorByteCount + j] = readBuffer[j + bufferWallLeft];
        } else {
            result = read_disk(sector, 1, &((uint8_t*)buffer)[i * sectorByteCount]);
        }

        if (result)
            break;
    }

    return result;
}


bool_t inode_write(inode_t* inode, uint64_t offset, uint64_t size, void* data)
{
    if ((offset < 0) || (offset + size > INODE_MAXSIZE_INDIR0))
        return 1;

    if (inode_getFlags(inode, INODE_FLAG_INDIR1 | INODE_FLAG_INDIR2 | INODE_FLAG_INDIR3))
        return 1;

    if (inode_getFlags(inode, INODE_FLAG_ISOPEN))
        return 1;

    uint64_t sectors = (size + sectorByteCount - 1) / sectorByteCount;

    uint64_t start_sector = offset / sectorByteCount;
    uint64_t first_sector_offset = offset % sectorByteCount;

    uint64_t end_sector = start_sector + sectors - 1;
    uint64_t end_sector_offset = size % sectorByteCount;

    bool_t result = 0;

    for (uint64_t i = start_sector; i < start_sector + sectors; i++)
    {
        uint64_t sector = inode->direct[i];

        if (!sector) {
            sector = alloc_sector();
            inode->direct[i] = sector;
        }

        uint64_t bufferWallLeft = 0;
        uint64_t bufferWallRight = sectorByteCount;

        if (i == start_sector)
            bufferWallLeft = first_sector_offset;

        if (i == end_sector)
            bufferWallRight = end_sector_offset;

        if (bufferWallLeft || (bufferWallRight != sectorByteCount))
        {
            uint8_t writeBuffer[sectorByteCount];
            result = read_disk(sector, 1, writeBuffer);
            for (uint64_t j = 0; j < bufferWallRight - bufferWallLeft; j++)
                writeBuffer[j + bufferWallLeft] = ((uint8_t*)data)[i * sectorByteCount + j];
            result |= write_disk(sector, 1, writeBuffer);
        } else {
            result = write_disk(sector, 1, &((uint8_t*)data)[i * sectorByteCount]);
        }

        if (result)
            break;
    }

    if (!result && offset + size > inode->size)
        inode->size = offset + size;

    inode_updateParent(inode);

    return result;
}


void inode_setParent(inode_t* inode, inode_t* parent)
{
    if (!inode_getFlags(parent, INODE_FLAG_FOLDER))
        return;

    uint64_t parent_max_inodes = INODE_MAXSIZE_INDIR0 / sizeof(inode_t);
    
    if (parent->modified == parent_max_inodes)
        return;

    bool_t result = inode_write(parent, parent->modified++ * sizeof(inode_t), sizeof(inode_t), inode);

    inode->parent = parent;

    return;
}


void inode_updateParent(inode_t* inode)
{
    inode_t* parent = inode->parent;

    if (!parent)
        return;

    if (!inode_getFlags(parent, INODE_FLAG_FOLDER))
        return;

    inode_t buffer[parent->modified];
    bool_t result = inode_read(parent, 0, parent->size, buffer);
    if (!result)
        return;

    for (uint64_t i = 0; i < parent->modified; i++)
    {
        if (!strncmp(inode->name, &buffer[i].name[0], INODE_MAX_NAMESZ))
        {
            inode_write(parent, i * sizeof(inode_t), sizeof(inode_t), inode);
            break;
        }
    }

    return;
}


// MARK: FILES
inode_t* create_new_file_in_inode(inode_t* inode, char* relpath, char* name)
{
    return NULL;
}


inode_t* create_new_file(char* path, char* name)
{
    if (!path || !name || !*path || !*name)
        return NULL;

    if ((*path == '/') && (!*++path))       // creating file under root directory
    {
        if (fileRoot->inode_count == fileRoot->inode_max)
            return NULL;

        inode_t* inode = &rootdir[fileRoot->inode_count++];
        inode_create_noalloc(inode, name);

        if (_immediatelySaveRootOnFileCreation)
            inode_saveRoot();

        return inode;
    } // else: create file under a folder

    // search for next folder name
    char path0[INODE_MAX_NAMESZ] = {0};
    uint64_t i = 0;
    while (*path && *path != '/')
        path0[i++] = *path++;
        
    // search for inode
    for (uint64_t i = 0; i < fileRoot->inode_count; i++)
    {
        if (!strncmp(path0, &rootdir[i].name[0], INODE_MAX_NAMESZ)) {
            return create_new_file_in_inode(&rootdir[i], ++path, name);
        }
    }

    return NULL;    // path not found
}
