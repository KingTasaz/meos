#ifndef DISK_H
#define DISK_H

#include "types.h"

uint64_t disk_size(void);
bool_t read_disk(uint64_t sector, uint8_t sectors, void* buffer);
bool_t write_disk(uint64_t sector, uint8_t sectors, void* data);

extern void outb(uint8_t data, uint16_t pin);
extern void outw(uint16_t data, uint16_t pin);
extern uint16_t inw(uint16_t pin);
extern uint8_t inb(uint16_t pin);

#endif
