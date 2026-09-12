#include "types.h"
#include "kernel.h"
#include "timer.h"


// 1 tick = 10 milliseconds
volatile uint64_t ticks = 0;


uint64_t getticks(void) 
{
    return ticks;
}


void delay(uint64_t milliseconds)
{
    uint64_t ticks_to_wait = (milliseconds * TIMER_HZ + 999) / 1000;
    uint64_t target = ticks + ticks_to_wait;
    
    while (ticks < target)
        hlt;
}

