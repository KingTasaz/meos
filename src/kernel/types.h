#ifndef TYPES_H
#define TYPES_H

typedef unsigned char       uint8_t;
typedef unsigned short      uint16_t;
typedef unsigned int        uint32_t;
typedef unsigned long long  uint64_t;

typedef signed char         int8_t;
typedef signed short        int16_t;
typedef signed int          int32_t;
typedef signed long long    int64_t;

typedef uint8_t byte;
typedef uint16_t word;
typedef uint32_t dword;
typedef uint64_t qword;

typedef uint8_t bool_t;
#define true 1
#define false 0

typedef struct MemoryMapEntry {
    uint64_t base;      // physical address
    uint64_t length;    // size
    uint32_t type;      // "1 = useable"
    uint32_t acpi;      // extra bios info
} MemoryMapEntry;

#define MemoryMapType_FREE               1
#define MemoryMapType_RESERVED           2
#define MemoryMapType_ACPI_RECLAIMABLE   3
#define MemoryMapType_ACPI_NVS           4
#define MemoryMapType_BAD                5

#endif