#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"

extern bool_t scheduling_enabled;

// MARK: Timings
#define TIMER_HZ 100

typedef struct {
    uint64_t r15;
    uint64_t r14;
    uint64_t r13;
    uint64_t r12;
    uint64_t r11;
    uint64_t r10;
    uint64_t r9;
    uint64_t r8;
    uint64_t rdi;
    uint64_t rsi;
    uint64_t rbp;
    uint64_t rbx;
    uint64_t rdx;
    uint64_t rcx;
    uint64_t rax;

    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
} interrupt_frame_t;

// Get the current number of passed ticks.
// each tick represents ~10 milliseconds.
// Should NOT be used for accurate timekeeping
uint64_t getticks(void);

// Halt cpu execution for the desired length of time.
// not intended for long waits as it will peg CPU usage at 100%
void delay(uint64_t milliseconds);




// MARK: Tasks
typedef struct task_t {
    uint64_t rsp;
} task_t;


void scheduler_init(void);

// Creates a new task to be added to scheduling
task_t* create_task(void (*entry)(void));



#endif