#include "scheduler.h"

#include "kernel.h"
#include "types.h"
#include "memory.h"
#include "kapi.h"
#include "keyboard.h"
#include "terminal.h"

#define TASK_STACK_SIZE PAGE_SIZE
#define TASK_STACK_BASE 0xFFFFFFFF90000000ULL

task_t kernel_task;

task_t* current_task;
task_t* next_task;

bool_t scheduling_enabled = false;

void test_task(void);
extern void test_task2(void);

// MARK: Timings
// 1 tick = 10 milliseconds
volatile uint64_t ticks = 0;
uint64_t switches = 0;


uint64_t tick(interrupt_frame_t* frame)
{
    ticks++;

    if (scheduling_enabled && !isPanic) {
        //printf("SWITCHING from %x to %x\n", (uint64_t)current_task, (uint64_t)next_task);

        current_task->rsp = (uint64_t)frame;
        //printf("rsp: %x, ss: %x\n", frame->rsp, frame->ss);
        //frame->rsp = (uint64_t)frame + sizeof(interrupt_frame_t);
        //frame->ss = 0ULL;

        task_t* temp = current_task;
        current_task = next_task;
        next_task = temp;

        switches++;
        return current_task->rsp;
    }

    return (uint64_t)frame;
}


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


void helper(uint64_t rax)
{
    printf("RAX: %x\n", rax);

    if (rax > 0xFFFFFFFF90000000)
        halt();
}


// MARK: Tasking
void test_task(void) {
    while (1)
        printf("a");
}


void scheduler_init(void)
{
    printf("Current scheduler switches: %d\n", switches);

    current_task = &kernel_task;
    
    next_task = create_task(test_task);

    printf("task: %x\n", (uint64_t)next_task);
    printf("phys: %x\n", getPhysicalAddress((uint64_t)next_task));

    uint64_t va = 0xF40204008;
    uint64_t pml4i = (va >> 39) & 0x1FF;
    uint64_t pdpti = (va >> 30) & 0x1FF;
    uint64_t pdi   = (va >> 21) & 0x1FF;
    uint64_t pti   = (va >> 12) & 0x1FF;
    uint64_t* const pml4 = (uint64_t*)PML4_VIRTUAL;
    uint64_t pml4e = pml4[pml4i];
    uint64_t* pdpt = (uint64_t*)(KERNEL_virtualBase + (pml4e & ~0xFFFULL));
    uint64_t pdpte = pdpt[pdpti];
    uint64_t* pd = (uint64_t*)(KERNEL_virtualBase + (pdpte & ~0xFFFULL));
    uint64_t pde = pd[pdi];
    uint64_t* pt = (uint64_t*)(KERNEL_virtualBase + (pde & ~0xFFFULL));
    printf("PML4E: %x\n", pml4e);
    printf("PDPTE: %x\n", pdpte);
    printf("PDE:   %x\n", pde);
    printf("PTE:   %x\n", pt[pti]);


    if (next_task)
        scheduling_enabled = true;
    else
        printf("FAILED TO CREATE NEXT TASK!\n");
}


task_t* create_task(void (*entry)(void))
{
    task_t* task = kmalloc(sizeof(task_t));

    if (!task)
        return NULL;

    uint64_t physical_stack = alloc_page();
    
    if (!physical_stack) {
        kfree(task);
        return NULL;
    }

    uint64_t virtual_stack = TASK_STACK_BASE;
    
    map_page(virtual_stack, physical_stack, PAGE_WRITE);

    uint64_t rsp = virtual_stack + PAGE_SIZE;

    // iretq frame
    rsp -= 8;
    *(uint64_t*)rsp = 0x10ULL;              // SS
    
    rsp -= 8;
    *(uint64_t*)rsp = virtual_stack + PAGE_SIZE;    // RSP

    rsp -= 8;
    *(uint64_t*)rsp = 0x202;             // RFLAGS

    rsp -= 8;
    *(uint64_t*)rsp = 0x08;              // CS

    rsp -= 8;
    *(uint64_t*)rsp = (uint64_t)entry;   // RIP

    // ISR-saved registers
    for (int i = 0; i < 15; i++) {
        rsp -= 8;
        *(uint64_t*)rsp = 0;
    }


    task->rsp = rsp;

    return task;
}


// Handles user syscalls
uint64_t syscall_dispatch(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3)
{
    //printf("syscall %d %d %d %d\n", num, a1, a2, a3);

    switch (num) {
        case SYS_PUTC:
            putc((char)a1);
            return 0;
        case SYS_GETCHAR:
            return (uint64_t)getchar();
        case SYS_EXIT:
            do_process_exit((int)a1);   // see below — this one doesn't return normally
            return 0;                   // unreachable
        default:
            return (uint64_t)-1;
    }
}