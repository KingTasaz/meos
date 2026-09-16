#ifndef KAPI_H
#define KAPI_H

typedef struct kernel_api_t {
    void (*putc)(char c);
    void (*printf)(const char* __restrict__ format, ...);
} kernel_api_t;

#endif