#ifndef TIMER_H
#define TIMER_H

#define TIMER_HZ 100

#include "types.h"

// Get the current number of passed ticks.
// each tick represents ~10 milliseconds.
// Should NOT be used for accurate timekeeping
uint64_t getticks(void);

// Halt cpu execution for the desired length of time.
// not intended for long waits as it will peg CPU usage at 100%
void delay(uint64_t milliseconds);

#endif