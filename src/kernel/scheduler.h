#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"
#include "disk.h"

extern bool_t scheduling_enabled;

// MARK: Timings
#define TIMER_HZ 500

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


struct tss_entry_struct {
	uint32_t prev_tss; // The previous TSS - with hardware task switching these form a kind of backward linked list.
	uint32_t esp0;     // The stack pointer to load when changing to kernel mode.
	uint32_t ss0;      // The stack segment to load when changing to kernel mode.
	// Everything below here is unused.
	uint32_t esp1; // esp and ss 1 and 2 would be used when switching to rings 1 or 2.
	uint32_t ss1;
	uint32_t esp2;
	uint32_t ss2;
	uint32_t cr3;
	uint32_t eip;
	uint32_t eflags;
	uint32_t eax;
	uint32_t ecx;
	uint32_t edx;
	uint32_t ebx;
	uint32_t esp;
	uint32_t ebp;
	uint32_t esi;
	uint32_t edi;
	uint32_t es;
	uint32_t cs;
	uint32_t ss;
	uint32_t ds;
	uint32_t fs;
	uint32_t gs;
	uint32_t ldt;
	uint16_t trap;
	uint16_t iomap_base;
} __attribute__((packed));

typedef struct tss_entry_struct tss_entry_t;

// Get the current number of passed ticks.
// each tick represents ~10 milliseconds.
// Should NOT be used for accurate timekeeping
uint64_t getticks(void);

// Halt cpu execution for the desired length of time.
// not intended for long waits as it will peg CPU usage at 100%
void delay(uint64_t milliseconds);


// MARK: Context Switching
#define USER_LOAD_ADDR 			0x00400000   // user.ld 
#define USER_ARGS_ADDR 			0x00500000
#define USER_STACK_ADDR 		0x00600000
#define USER_HEAP_ADDR 			0x20000000
#define SHARED_FB_VIRT_ADDR 	0x10000000ULL
#define USER_SHARED_ADDR 		0x30000000ULL

#define CAP_KERNEL			(1 << 0)	// Kernel Process
#define CAP_DRIVER 			(1 << 1)	// Driver Process (just a label)
#define CAP_FRAMEBUFFER		(1 << 2)	// Video Framebuffer Access

typedef struct task_t {
    uint64_t rsp;
} task_t;

typedef struct {
    uint64_t rbx, rbp, r12, r13, r14, r15, rsp, rflags, rip;
} kernel_context_t;

extern uint64_t save_context(kernel_context_t* ctx);
extern void restore_context(kernel_context_t* ctx, uint64_t retval);

#define MAIL_SIZE 4096

typedef struct program_mailbox {
	uint64_t mailStart;			// Mail protocol:
	uint64_t mailEnd;			// The kernel will handle sending mail to programs on request
	uint64_t mailRead;			// programs are responsible for periodically checking their mail.
	uint8_t mailBytes;			// amount of mail in the box teehee
	uint8_t mail[MAIL_SIZE];	// Otherwise, a full mailbox cannot recieve more mail and calls
	uint64_t inboxCount;		// will be dropped.
} program_mailbox;


typedef struct program_t {
	char name[32];
	uint64_t id;				// index in program master array
	uint64_t rsp;				// user mode context
	uint64_t priority;			// 0 = highest, 2 = lowest
	bool_t alive;				// whether the program is still running
	int exit_code;
	kernel_context_t return_context;
	uint64_t cr3;				// pml4 mapping
	uint64_t capabilities;
	uint64_t wake_tick;

	uint64_t page_count;
	uint64_t user_stack;
	void* kernel_stack;			// private ring0 stack
	uint64_t kernel_stack_top;
	uint64_t args_page;
	uint64_t heap_brk;
	uint64_t heap_mapped_end;
	uint64_t shared_next;

	program_mailbox* mailbox;
} program_t;


void scheduler_init(void);

// Creates a new task to be added to scheduling
program_t* create_program(inode_t* file, char* name);
program_t* create_program_with_capabilities(inode_t* file, char* name, uint64_t capabilities, uint64_t priority);

void kill_process(program_t* target);

program_t* getCurrentProgram(void);

extern void jump_usermode(void (*entry)(char* args), void* stack, uint64_t args);
extern void switch_to_task(uint64_t rsp);
extern void finish_exit_switcher(uint64_t kstack, uint64_t ustack, uint64_t pcount, uint64_t apage, uint64_t temp_stack);

void syscall_sub_sendmail(program_t* target, uint64_t size, uint8_t* data);


#endif