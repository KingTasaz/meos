#include "disk.h"

#include "kernel.h"
#include "types.h"
#include "memory.h"
#include "embedded.h"
#include "graphics.h"
#include "keyboard.h"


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
#define KERNEL_RESERVED_SECTORS 2048     // first X sectors will be reserved for the kernel (for what? idk)
static const uint64_t magicNumbers = 0xFFFFDEADBEEFFDAF;

bool_t filesystem_found_onBoot = false;
uint16_t fileRootBuffer[256];
filesystem_superblock_t* fileRoot = (filesystem_superblock_t*)fileRootBuffer;
uint8_t* bitmap;
inode_t* rootdir;

bool_t _immediatelySaveRootOnFileAction = true;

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

        //debug_putc('r');
        insw(ATA_DATA, _buffer, sectorWordCount);
        //for (uint64_t w = 0; w < sectorWordCount; w++)
        //    _buffer[w] = inw(ATA_DATA);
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

        //debug_putc('w');
        outsw(ATA_DATA, buffer, sectorWordCount);
        //for (uint64_t w = 0; w < sectorWordCount; w++)
        //    outw(buffer[w], ATA_DATA);
    }

    outb(ATA_CMD_CACHE_FLUSH, ATA_COMMAND);

    do {
        status = inb(ATA_STATUS);
    } while (status & 0x80);

    if (status & 0x01)
        return 1;

    return 0;
}


void create_root_directories(void)
{
    /*
    | - / (root)
    | - -> bin/             (system binaries/programs)
    |
    | - -> usr/             (user data)
    | - - | -> Desktop/     (home page)
    | - - | -> Documents/   (user's files)
    | - - | -> Downloads/   (default path for downloaded files)
    | - - | -> bin/         (user binaries/programs)
    | - - | -> config/      (user configurations)
    | - - | - - | home.bmp      (desktop wallpaper)
    |
    | - -> drv/             (user data)
    |
    | - -> sys/             (user data)
    
    */


    inode_create("root");
    inode_setFlag(rootdir, INODE_FLAG_FOLDER, true);

    inode_t* bin = create_new_file("/", "bin", NULL);
    inode_setFlag(bin, INODE_FLAG_FOLDER, true);

    inode_t* drv = create_new_file("/", "drv", NULL);
    inode_setFlag(drv, INODE_FLAG_FOLDER | INODE_FLAG_RESTRICTED, true);

    inode_t* usr = create_new_file("/", "usr", NULL);
    inode_setFlag(usr, INODE_FLAG_FOLDER, true);
        create_new_file_with_flags("", "Desktop", usr, INODE_FLAG_FOLDER);
        create_new_file_with_flags("", "Documents", usr, INODE_FLAG_FOLDER);
        create_new_file_with_flags("", "Downloads", usr, INODE_FLAG_FOLDER);
        create_new_file_with_flags("", "bin", usr, INODE_FLAG_FOLDER);
        create_new_file_with_flags("", "config", usr, INODE_FLAG_FOLDER);

    inode_t* sys = create_new_file_with_flags("/", "sys", NULL, INODE_FLAG_FOLDER);
        create_new_file_with_flags("", "icons", sys, INODE_FLAG_FOLDER);

    //inode_t* f1 = create_new_file("/", "f1", NULL);
}

void create_embedded_files(void)
{
    for (int i = 0; i < sizeof(embedded_files)/sizeof(embedded_files[0]); i++)
    {
        embedded_file_t* f = &embedded_files[i];
        uint64_t size = (f->end - f->start) * 8;

        printf("Creating %s/%s (%d bytes)... ", f->path, f->name, size);
        draw_screen_framebuffer();
        inode_t* file = create_new_file_with_flags(f->path, f->name, NULL, f->flags);

        bool_t result = inode_write(file, 0, size, f->start);

        if (result)
            printf("failed.\n");
        else
            printf("done.\n");

        //halt();
    }
}


void disk_init(void)
{
    printf("\nInitializing Disk...\n");

    read_disk(KERNEL_RESERVED_SECTORS, 1, fileRootBuffer);
    printf("root magic: %x\n", fileRoot->magic);
    bool_t filesystem_detected = fileRoot->magic == magicNumbers;

    if (!filesystem_detected && fileRoot->magic)
    {
        set_text_colour(col_red);
        printf("WARNING!\n");
        printf("Possible disk corruption (Unexpected Magic Value)\n");
        printf("Press 'y' key to continue...");
        while (kgetchar() != 'y') {};
        set_text_colour(col_white);
    }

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
        _immediatelySaveRootOnFileAction = false;
        create_root_directories();
        create_embedded_files();
        _immediatelySaveRootOnFileAction = true;
        inode_saveRoot();
    } else {
        read_disk(fileRoot->bitmap_start, fileRoot->bitmap_sectors, bitmap);
        inode_loadRoot();
    }

    // Print Data
    printf("Root Mounted\n");
    printf("- Inodes: sector: %d, nodes %d / %d\n", fileRoot->inode_start, fileRoot->inode_count, fileRoot->inode_max);
    printf("- Bitmap: %d taking %d sectors\n", fileRoot->bitmap_start, fileRoot->bitmap_sectors);
    printf("- Data Start: %d\n\n", fileRoot->data_start);

    /*
    printf("Root Directory (%d inodes):\n", rootdir->modified);
    for (uint64_t i = 0; i < rootdir->modified; i++)
    {
        char name[INODE_MAX_NAMESZ] = {0};
        inode_t* node = get_file_from_index(NULL, i, name);
        printf("/%s         %d bytes | (%d) (%d)", name, node->size, node->index, node->modified);

        if (inode_getFlags(node, INODE_FLAG_FOLDER))
        {
            for (uint64_t j = 0; j < node->modified; j++)
            {
                char name2[INODE_MAX_NAMESZ] = {0};
                inode_t* node2 = get_file_from_index(node, j, name2);
                newline();
                printf("/%s/%s         %d bytes", name, name2, node2->size);
            }
        }

        newline();
    }
    */

    newline();
}



// MARK: INODES
void inode_saveRoot(void)
{
    // Save Inodes
    uint8_t used_sectors = (fileRoot->inode_count * sizeof(inode_t) + sectorByteCount - 1) / sectorByteCount;
    bool_t result = write_disk(fileRoot->inode_start, used_sectors, (void*)rootdir);

    // Save fileroot
    write_disk(KERNEL_RESERVED_SECTORS, 1, fileRootBuffer);
}

void inode_loadRoot(void)
{
    bool_t result = read_disk(fileRoot->inode_start, (uint8_t)fileRoot->inode_sectors, (void*)rootdir);
}


inode_handle_t* inode_create(const char* name)
{
    if (!name | !*name)
        return NULL;             // inodes must have a name

    if (fileRoot->inode_count == fileRoot->inode_max)
        return NULL;

    //printf("Creating new inode: %s\n", name);

    inode_t* inode = &rootdir[fileRoot->inode_count++];
    memset((char*)inode, 0, sizeof(inode_t));
    
    inode_handle_t* handle = kmalloc(sizeof(inode_handle_t));
    memset((char*)handle, 0, sizeof(inode_handle_t));

    handle->index = fileRoot->inode_count - 1;
    inode->index = fileRoot->inode_count - 1;

    for (int c = 0; c < INODE_MAX_NAMESZ - 1; c++)
    {
        if (!name[c])
            break;

        handle->name[c] = name[c];
    }

    return handle;
}


void inode_setFlag(inode_t* inode, uint64_t flags, bool_t set)
{
    if (set)
        inode->flags |= flags;
    else
        inode->flags &= ~flags;

    if (_immediatelySaveRootOnFileAction)
        inode_saveRoot();
}


// Index a sector within an inode_t, accounting for indirection levels
static bool_t inode_resolve_sector(inode_t* inode, uint64_t sector_index, bool_t create, uint64_t* out_sector)
{
    //printf("Resolve sector: %d of %x (mode %d)\n", sector_index, inode, create);

    // do we need indirection?
    if (sector_index < INODE_MAX_DIRECT)
    {
        uint64_t sector = inode->direct[sector_index];
        if (!sector) {
            if (!create)
                return 1;
            sector = alloc_sector();
            if (!sector)
                return 1;
            inode->direct[sector_index] = sector;
        }
        *out_sector = sector;
        return 0;
    }

    // yes we do
    uint64_t j = sector_index - INODE_MAX_DIRECT;

    int level;
    uint64_t* root;
    uint64_t idx[3];

    // figure out how much indirection
    if (j < INODE_MAX_INDRCT)
    {
        level = 1;
        root = &inode->indirect0;
        idx[0] = j;
    }
    else if (j < INODE_MAX_INDRCT + INODE_MAX_INDRCT * INODE_MAX_INDRCT)
    {
        level = 2;
        root = &inode->indirect1;
        j -= INODE_MAX_INDRCT;
        idx[0] = j / INODE_MAX_INDRCT;
        idx[1] = j % INODE_MAX_INDRCT;
    }
    else
    {
        level = 3;
        root = &inode->indirect2;
        j -= INODE_MAX_INDRCT + INODE_MAX_INDRCT * INODE_MAX_INDRCT;
        const uint64_t sq = INODE_MAX_INDRCT * INODE_MAX_INDRCT;
        if (j >= sq * INODE_MAX_INDRCT)
            return 1;   // beyond triple-indirect capacity
        idx[0] = j / sq;
        idx[1] = (j / INODE_MAX_INDRCT) % INODE_MAX_INDRCT;
        idx[2] = j % INODE_MAX_INDRCT;
    }

    // read indirection block
    indirect_block_t block;
    uint64_t block_sector = *root;

    if (!block_sector) {
        if (!create)
            return 1;
        block_sector = alloc_sector();
        if (!block_sector)
            return 1;
        memset((char*)&block, 0, sizeof(block));
        if (write_disk(block_sector, 1, &block))
            return 1;
        *root = block_sector;
    } else {
        if (read_disk(block_sector, 1, &block))
            return 1;
    }

    // walk down levels
    for (int depth = 0; depth < level - 1; depth++)
    {
        uint64_t next_sector = block.pointers[idx[depth]];

        // allocate sector if needed
        if (!next_sector) {
            if (!create)
                return 1;
            next_sector = alloc_sector();
            if (!next_sector)
                return 1;

            indirect_block_t new_block;
            memset((char*)&new_block, 0, sizeof(new_block));
            if (write_disk(next_sector, 1, &new_block))
                return 1;

            block.pointers[idx[depth]] = next_sector;
            if (write_disk(block_sector, 1, &block))
                return 1;
        }

        // jump down to next block
        block_sector = next_sector;
        if (read_disk(block_sector, 1, &block))
            return 1;
    }

    // arrived at sector
    uint64_t data_idx = idx[level - 1];
    uint64_t sector = block.pointers[data_idx];

    if (!sector) {
        if (!create)
            return 1;
        sector = alloc_sector();
        if (!sector)
            return 1;
        block.pointers[data_idx] = sector;
        if (write_disk(block_sector, 1, &block))
            return 1;
    }

    *out_sector = sector;
    return 0;
}


bool_t inode_read(inode_t* inode, uint64_t offset, uint64_t size, void* buffer)
{
    //printf("inode read: %d %d %d / %d", inode, offset, size, inode->size);

    if (offset + size > inode->size)
        size = inode->size - offset;

    uint64_t start_sector = offset / sectorByteCount;
    uint64_t first_sector_offset = offset % sectorByteCount;

    uint64_t end_offset = offset + size;
    uint64_t end_sector = (end_offset - 1) / sectorByteCount;

    bool_t result = 0;
    uint64_t buf_pos = 0;

    for (uint64_t i = start_sector; i <= end_sector; i++)
    {
        uint64_t sector;
        if (inode_resolve_sector(inode, i, false, &sector)) {
            result = 1;
            break;
        }

        uint64_t wallLeft  = (i == start_sector) ? first_sector_offset : 0;
        uint64_t wallRight = (i == end_sector) ? (end_offset - i * sectorByteCount) : sectorByteCount;
        uint64_t chunk = wallRight - wallLeft;

        if (wallLeft || wallRight != sectorByteCount)
        {
            uint8_t readBuffer[sectorByteCount];
            result = read_disk(sector, 1, readBuffer);
            for (uint64_t j = 0; j < chunk; j++)
                ((uint8_t*)buffer)[buf_pos + j] = readBuffer[wallLeft + j];
        } else {
            result = read_disk(sector, 1, &((uint8_t*)buffer)[buf_pos]);
        }

        buf_pos += chunk;

        if (result)
            break;
    }

    return result;
}


bool_t inode_write(inode_t* inode, uint64_t offset, uint64_t size, void* data)
{
    if (offset + size > INODE_MAX_SIZE)
        return 1;

    //printf("a (%x)\n", inode);
    if (inode_getFlags(inode, INODE_FLAG_ISOPEN))
        return 1;
    //printf("a\n");

    uint64_t start_sector = offset / sectorByteCount;
    uint64_t first_sector_offset = offset % sectorByteCount;

    uint64_t end_offset = offset + size;
    uint64_t end_sector = (end_offset - 1) / sectorByteCount;

    bool_t result = 0;
    uint64_t buf_pos = 0;

    for (uint64_t i = start_sector; i <= end_sector; i++)
    {
        uint64_t sector;
        if (inode_resolve_sector(inode, i, true, &sector)) {
            result = 1;
            break;
        }

        uint64_t wallLeft  = (i == start_sector) ? first_sector_offset : 0;
        uint64_t wallRight = (i == end_sector) ? (end_offset - i * sectorByteCount) : sectorByteCount;
        uint64_t chunk = wallRight - wallLeft;

        if (wallLeft || wallRight != sectorByteCount)
        {
            uint8_t writeBuffer[sectorByteCount];
            result = read_disk(sector, 1, writeBuffer);
            for (uint64_t j = 0; j < chunk; j++)
                writeBuffer[wallLeft + j] = ((uint8_t*)data)[buf_pos + j];
            result |= write_disk(sector, 1, writeBuffer);
        } else {
            result = write_disk(sector, 1, &((uint8_t*)data)[buf_pos]);
        }

        buf_pos += chunk;

        if (result)
            break;
    }

    if (!result && (offset + size > inode->size))
        inode->size = offset + size;

    if (_immediatelySaveRootOnFileAction)
        inode_saveRoot();

    return result;
}


// MARK: FILES
inode_t* create_new_file(const char* path, const char* name, inode_t* parent)
{
    // TODO: ensure the file name is not already taken lol
    // ^^ this wouldnt cause any hard errors i dont think but youd probably end up
    //    with a file that is unable to be opened or deleted (unless you use index)

    if (!parent)
        parent = rootdir;

    if (!inode_getFlags(parent, INODE_FLAG_FOLDER))
        return NULL;

    if (*path == '/')
        path++;

    char path0[INODE_MAX_NAMESZ] = {0};
    int i = 0;
    while (*path && *path != '/' && i < INODE_MAX_NAMESZ)
        path0[i++] = *path++;

    if (!path0[0]) {   // make inode in parent
        inode_handle_t* new_inode_handle = inode_create(name);
        inode_write(parent, parent->modified * sizeof(inode_handle_t), sizeof(inode_handle_t), new_inode_handle);
        parent->modified++;
        if (_immediatelySaveRootOnFileAction)
            inode_saveRoot();
        inode_t* new_inode = &rootdir[new_inode_handle->index];

        if (inode_getFlags(parent, INODE_FLAG_READONLY))
            inode_setFlag(new_inode, INODE_FLAG_READONLY, true);
        if (inode_getFlags(parent, INODE_FLAG_RESTRICTED))
            inode_setFlag(new_inode, INODE_FLAG_RESTRICTED, true);

        kfree(new_inode_handle);
        return new_inode;
    }

    //printf("b %d\n", parent->size);

    // else: search parent for path0
    //printf("searching for %s...\n", path0);
    inode_handle_t children[parent->modified];
    inode_read(parent, 0, parent->modified * sizeof(inode_handle_t), children);
    for (uint64_t i = 0; i < parent->modified; i++)
    {
        //printf("%s, %s\n", name, children[i].name);
        if (!strncmp(path0, children[i].name, INODE_MAX_NAMESZ))
            return create_new_file(path, name, &rootdir[children[i].index]);
    }
    
    return NULL;
}


static inline inode_t* create_new_file_with_flags(const char* path, const char* name, inode_t* parent, uint64_t flags)
{
    inode_t* inode = create_new_file(path, name, parent);

    if (inode)
        inode_setFlag(inode, flags, true);

    return inode;
}


inode_t* get_file(inode_t* parent, char* path)
{
    if (*path == '/')
        path++;

    char path0[INODE_MAX_NAMESZ] = {0};
    uint64_t i = 0;
    while (*path && *path != '/' && i < INODE_MAX_NAMESZ)
        path0[i++] = *path++;

    if (!parent)
        parent = rootdir;

    if (!path0[0])
        return parent;

    if (!inode_getFlags(parent, INODE_FLAG_FOLDER))
        return NULL;

    // search in parent
    inode_handle_t parent_inodes[parent->modified];
    inode_read(parent, 0, parent->modified * sizeof(inode_handle_t), parent_inodes);
        
    // search for inode
    for (uint64_t i = 0; i < parent->modified; i++)
    {
        if (!strncmp(path0, parent_inodes[i].name, INODE_MAX_NAMESZ)) {
            if (*path == '/')
                return get_file(&rootdir[parent_inodes[i].index], path);
            else {
                return &rootdir[parent_inodes[i].index];
            }
        }
    }

    return NULL;
}


inode_t* get_file_from_index(inode_t* parent, uint64_t index, char* name_buffer)
{
    //printf("\nget index %d from %d\n", index, parent);

    if (!parent)
        parent = rootdir;

    if (index > parent->modified)
        return NULL;

    if (!inode_getFlags(parent, INODE_FLAG_FOLDER))
        return NULL;

    inode_handle_t parent_inodes[parent->modified];
    inode_read(parent, 0, parent->modified * sizeof(inode_handle_t), parent_inodes);

    if (name_buffer)
        strncpy(name_buffer, parent_inodes[index].name, INODE_MAX_NAMESZ);

    //printf("inode: %d name: %s\n", &rootdir[parent_inodes[index].index], parent_inodes[index].name);

    return &rootdir[parent_inodes[index].index];
}
