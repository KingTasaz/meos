#include "disk.h"

#include "kernel.h"
#include "types.h"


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


uint64_t disk_size(void)
{
    printf("Calculating disk size...\n");
    outb(0xA0, ATA_HDDEVSEL);

    outb(0, ATA_SECCOUNT0);
    outb(0, ATA_LBA0);
    outb(0, ATA_LBA1);
    outb(0, ATA_LBA2);

    outb(ATA_CMD_IDENTIFY, ATA_COMMAND);

    uint16_t identify[256];
    for (int i = 0; i < 256; i++)
        identify[i] = inw(ATA_DATA);

    uint32_t sectors = ((uint32_t)identify[61] << 16) | identify[60];
    uint64_t disk_space = (uint64_t)sectors * 512;

    return disk_space;
}

bool_t read_disk(uint64_t sector, uint8_t sectors, void* buffer)
{
    // Select sector
    sector &= 0x0FFFFFFF;
    outb((sector >> 24) | 0b11100000, ATA_HDDEVSEL);
    outb(sectors, ATA_SECCOUNT0);
    outb(sector, ATA_LBA0);
    outb((sector >> 8), ATA_LBA1);
    outb(sector >> 16, ATA_LBA2);

    // Prepare Read
    outb(ATA_CMD_READRTRY, ATA_COMMAND);

    uint8_t busy = 8;
    while (busy == 8) {
        busy = inb(ATA_COMMAND);
    }

    // Read
    for (uint64_t w = 0; w < sectors * 256; w++) // 256 words = 512 bytes
        ((uint16_t*)buffer)[w] = inw(ATA_DATA);

    return 0;
}

bool_t write_disk(uint64_t sector, uint8_t sectors, void* data)
{
    // Select sector
    sector &= 0x0FFFFFFF;
    outb((sector >> 24) | 0b11100000, ATA_HDDEVSEL);
    outb(sectors, ATA_SECCOUNT0);
    outb(sector, ATA_LBA0);
    outb((sector >> 8), ATA_LBA1);
    outb(sector >> 16, ATA_LBA2);

    // Prepare Write
    outb(ATA_CMD_WRITE, ATA_COMMAND);

    uint8_t busy = 8;
    while (busy == 8) {
        busy = inb(ATA_COMMAND);
    }

    // Write
    for (uint64_t w = 0; w < sectors * 256; w++) // 256 words = 512 bytes
        outw(((uint16_t*)data)[w], ATA_DATA);

    // Invalidate Cache
    outb(ATA_CMD_CACHE_FLUSH, ATA_COMMAND);

    busy = 8;
    while (busy == 8) {
        busy = inb(ATA_COMMAND);
    }

    return 0;
}