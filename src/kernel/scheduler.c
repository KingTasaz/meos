#include "scheduler.h"

#include "kernel.h"
#include "types.h"
#include "memory.h"
#include "kapi.h"
#include "keyboard.h"
#include "terminal.h"
#include "disk.h"
#include "graphics.h"
#include "mouse.h"

#define TASK_STACK_SIZE PAGE_SIZE
#define TASK_STACK_BASE 0xFFFFFFFF90000000ULL

#define PriorityLevelCount 3
#define ProgramsPerPriority 64

program_t masterArray[ProgramsPerPriority * PriorityLevelCount] = {0};
uint64_t masterCount = 0;

program_t* pArray[PriorityLevelCount][ProgramsPerPriority] = {0};
uint64_t pCount[PriorityLevelCount];    // number of programs in each pArray
uint64_t pIndex[PriorityLevelCount];    // current index in each pArray
uint64_t pEndId[PriorityLevelCount];    // ID of last program (to know when to dec pCount) 
uint8_t currentPriority = 0;

program_t* currentProgram;

bool_t scheduling_enabled = false;

static uint8_t exit_scratch_stack[2048] __attribute__((aligned(16)));
// ^^ temp stack so processes can exit without deleting their own stack while using it

// MARK: Timings
// 1 tick = 10 milliseconds
volatile uint64_t ticks = 0;
uint64_t switches = 0;

uint64_t kpml4;

static program_t* pick_next_program(void)
{
    for (uint64_t n = 0; n < masterCount * 2; n++) {
        currentPriority = (currentPriority + 1) % PriorityLevelCount;
        if (!pCount[currentPriority]) continue;
        pIndex[currentPriority] = (pIndex[currentPriority] + 1) % pCount[currentPriority];
        program_t* p = pArray[currentPriority][pIndex[currentPriority]];
        if (p->id != 0 && p->wake_tick <= ticks)
            return p;
    }
    return &masterArray[0];   // idle: kernel
}

uint64_t tick(interrupt_frame_t* frame)
{
    //printf("tick\n");
    ticks++;

    if (scheduling_enabled && !isPanic) {
        currentProgram->rsp = (uint64_t)frame;

        program_t* nextProgram = pick_next_program();

        if (nextProgram == currentProgram)
            return (uint64_t)frame;

        currentProgram = nextProgram;
        TSS->RSP0 = currentProgram->kernel_stack_top;
        asm volatile ("mov %0, %%cr3" :: "r"(currentProgram->cr3) : "memory");

        switches++;
        return currentProgram->rsp;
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

void scheduler_init(void)
{
    program_t* kernel = &masterArray[masterCount++];
    
    strncpy(kernel->name, "kernel", 31);
    kernel->id = 0;
    kernel->rsp = 0;    // unused
    kernel->kernel_stack = NULL;   // unused
    kernel->kernel_stack_top = 0;   // unused
    kernel->priority = 0;
    kernel->alive = true;
    kernel->exit_code = 0;
    kernel->cr3 = 0xB000;
    kpml4 = 0xB000;
    kernel->capabilities = CAP_KERNEL;


    currentProgram = kernel;
    pArray[0][0] = kernel;
    pCount[0]++;
    pEndId[0] = kernel->id;

    scheduling_enabled = true;
}


program_t* getNextArraySlot(void)
{
    uint64_t p = 0;
    while (p < ProgramsPerPriority * PriorityLevelCount)
    {
        program_t* slot = &masterArray[p];
        if (slot->alive) {
            p++;
            continue;
        }
        masterCount++;
        slot->id = p;
        return slot;
    }

    return NULL;
}

bool_t setNewProgramPriority(program_t* prog, int priority)
{
    if (priority > PriorityLevelCount)
        return false;   // invalid priority

    if (pCount[priority] == ProgramsPerPriority)
        return false;   // no space

    for (uint64_t s = 0; s < ProgramsPerPriority; s++) {
        if (pArray[priority][s])
            continue;
        pArray[priority][s] = prog; // assign program to slot
        prog->priority = priority;
        pCount[priority]++;
        return true;
    }

    return false;   // something went wrong
}


static void remove_from_priority_array(program_t* prog)
{
    uint8_t priority = prog->priority;
    for (uint64_t s = 0; s < pCount[priority]; s++)
    {
        if (pArray[priority][s] != prog)
            continue;

        for (uint64_t k = s; k < pCount[priority] - 1; k++)
            pArray[priority][k] = pArray[priority][k + 1];

        pArray[priority][pCount[priority] - 1] = NULL;
        pCount[priority]--;

        if (pCount[priority] && pIndex[priority] >= pCount[priority])
            pIndex[priority] %= pCount[priority];

        return;
    }
}


// clean up all memory used by the function  
// must be its own function because otherwise it deletes the memory that is currently running
__attribute__((noinline)) void finish_exit(void* kernel_stack, uint64_t user_stack, uint64_t page_count, uint64_t args_page)
{
    // TODO: This does not delete the mapped page tables (pdpt pd pt) and only removes an entry from them
    // this is a memory leak and i will fix it later

    // masterCount--; TODO are programs popped from array?? how should this work
    //                ^^ probably just copy last program into popped slot i guess?

    unmap_page(USER_ARGS_ADDR);
    free_page(args_page);
    kfree(kernel_stack);
    unmap_page(USER_STACK_ADDR);
    free_page(user_stack);
    for (uint64_t i = 0; i < page_count; i++) {
        uint64_t phys = unmap_page(USER_LOAD_ADDR + i * PAGE_SIZE);
        free_page(phys);
    }

    program_t* next = pick_next_program();
    currentProgram = next;
    TSS->RSP0 = next->kernel_stack_top;
    asm volatile ("mov %0, %%cr3" :: "r"(next->cr3) : "memory");

    switch_to_task(next->rsp);
}


void do_process_exit(int code)
{
    asm volatile ("cli");

    program_t* dying = currentProgram;
    dying->exit_code = code;
    dying->alive = false;

    unregister_driver(dying);

    remove_from_priority_array(dying);

    for (uint64_t addr = USER_HEAP_ADDR; addr < dying->heap_mapped_end; addr += PAGE_SIZE) {
        uint64_t phys = unmap_page(addr);
        free_page(phys);
    }

    kfree(dying->mailbox);

    void* kstack   = dying->kernel_stack;
    uint64_t ustack = dying->user_stack;
    uint64_t pcount = dying->page_count;
    uint64_t apage  = dying->args_page;

    void* new_top = exit_scratch_stack + sizeof(exit_scratch_stack);

    finish_exit_switcher((uint64_t)kstack, ustack, pcount, apage, (uint64_t)new_top);
    // ^ noreturn
}


void kill_process(program_t* target)
{
    if (!target->alive)
        return;

    if (target == currentProgram) {
        do_process_exit(-1);
        return;
    }

    unregister_driver(target);

    asm volatile ("cli");

    target->exit_code = -1;
    target->alive = false;
    remove_from_priority_array(target);

    uint64_t* target_pml4 = (uint64_t*)(KERNEL_virtualBase + target->cr3);

    unmap_page_in(target_pml4, USER_ARGS_ADDR);
    free_page(target->args_page);

    unmap_page_in(target_pml4, USER_STACK_ADDR);
    free_page(target->user_stack);

    kfree(target->mailbox);

    for (uint64_t i = 0; i < target->page_count; i++) {
        uint64_t phys = unmap_page_in(target_pml4, USER_LOAD_ADDR + i * PAGE_SIZE);
        free_page(phys);
    }

    for (uint64_t addr = USER_HEAP_ADDR; addr < target->heap_mapped_end; addr += PAGE_SIZE) {
        uint64_t phys = unmap_page_in(target_pml4, addr);
        free_page(phys);
    }

    // TODO: Unmap (but not free) user shared addresses here and in end process

    kfree(target->kernel_stack);

    asm volatile ("sti");
}

program_t* create_program(inode_t* file, char* name)
{
    return create_program_with_capabilities(file, name, 0, 2);
}

program_t* create_program_with_capabilities(inode_t* file, char* name, uint64_t capabilities, uint64_t priority)
{
    char kname[32];
    strncpy(kname, name, 32);
    kname[31] = '\0';

    dprintf("Creating new program: %s from %x\n", kname, file);
    // Ensure executable
    if (!inode_getFlags(file, INODE_FLAG_EXECUTABLE))
        return NULL;

    debug_putc('1');

    // Get program handle
    program_t* program = getNextArraySlot();
    if (!program)
        return NULL;

    debug_putc('2');

    uint64_t id = program->id;
    memset((char*)program, 0, sizeof(program_t));
    program->id = id;

    debug_putc('3');

    // create program space
    asm volatile ("cli");

    uint64_t new_cr3 = create_address_space();

    debug_putc('4');

    uint64_t old_cr3;
    asm volatile ("mov %%cr3, %0" : "=r"(old_cr3));
    asm volatile ("mov %0, %%cr3" :: "r"(new_cr3) : "memory");


    // allocate program memory
    uint64_t pages = (file->size + PAGE_SIZE - 1) / PAGE_SIZE;
    for (uint64_t i = 0; i < pages; i++) {
        uint64_t phys = alloc_page();   // assume success
        map_page(USER_LOAD_ADDR + i * PAGE_SIZE, phys, PAGE_WRITE | PAGE_USER);
    }

    // allocate user stack
    uint64_t stack_phys = alloc_page();
    map_page(USER_STACK_ADDR, stack_phys, PAGE_WRITE | PAGE_USER);
    void* stack_top = (void*)(USER_STACK_ADDR + PAGE_SIZE);

    // allocate kernel stack
    void* kstack = kmalloc(4096);
    uint64_t kstack_top = (uint64_t)kstack + 4096;

    // allocate program arguments
    void* args_phys_page = (void*)alloc_page();
    map_page(USER_ARGS_ADDR, (uint64_t)args_phys_page, PAGE_WRITE | PAGE_USER);

    // load program into memory
    bool_t result = inode_read(file, 0, file->size, (void*)USER_LOAD_ADDR);

    // load args into program
    //strncpy((char*)USER_ARGS_ADDR, args, PAGE_SIZE);

    program->mailbox = kmalloc(sizeof(program_mailbox));
    program->mailbox->inboxCount = 0;
    program->mailbox->mailEnd = 0;
    program->mailbox->mailRead = 0;


    // set up return stack
    uint64_t kframe_addr = kstack_top - sizeof(interrupt_frame_t);
    interrupt_frame_t* frame = (interrupt_frame_t*)kframe_addr;
    memset((char*)kframe_addr, 0, sizeof(interrupt_frame_t));

    frame->rip = (uint64_t)USER_LOAD_ADDR;
    frame->cs = (3 * 8) | 3;        // uCode + ring 3
    frame->rflags = 0x202;
    frame->rsp = (uint64_t)stack_top;
    frame->ss = (4 * 8) | 3;        // uData + ring 3


    // set up program
    strncpy(program->name, kname, 31);
    program->rsp = kframe_addr;
    program->kernel_stack = kstack;
    program->kernel_stack_top = kstack_top;
    program->alive = true;
    program->exit_code = 0;
    program->cr3 = new_cr3;
    program->capabilities = capabilities;

    program->page_count = pages;
    program->user_stack = stack_phys;
    program->args_page = (uint64_t)args_phys_page;
    program->heap_brk = USER_HEAP_ADDR;
    program->heap_mapped_end = USER_HEAP_ADDR;
    program->shared_next = USER_SHARED_ADDR;

    // insert into priority level (start program)
    bool_t slotted = setNewProgramPriority(program, priority);

    // restore current paging
    asm volatile ("mov %0, %%cr3" :: "r"(old_cr3) : "memory");

    dprintf("loading %s: file size %d, mapped pages %d (%d bytes)\n",
            kname, file->size, pages, pages * PAGE_SIZE);

    asm volatile ("sti");

    return program; 
}


program_t* getCurrentProgram(void)
{
    return currentProgram;
}


bool_t copy_to_user(void* user_dst, const void* kernel_src, uint64_t len)
{
    // TODO: validate user_dst actually falls within the caller's own
    // mapped, PAGE_USER region before writing
    memcpy(user_dst, kernel_src, len);
    return true;
}

// MARK: Syscalls
uint64_t syscall_sub_framebuffer(uint64_t a1, uint64_t a2, uint64_t a3)
{

    if (!(currentProgram->capabilities & CAP_FRAMEBUFFER))
        return 0;

    //asm volatile ("cli");
    //uint64_t old_cr3 = current_cr3();
    uint64_t ret = 0;

    switch (a1) {
        case SYS_GRAPHICS_CFB:
            ret = create_screen_framebuffer();
            break;
        case SYS_GRAPHICS_MAP:
            ret = map_framebuffer_to_program(currentProgram, a2);
            break;
        case SYS_GRAPHICS_GEa:
            ret = (uint64_t)get_buffer_size(a2);
            break;
        case SYS_GRAPHICS_GEb:
            ret = (uint64_t)get_buffer_width(a2);
            break;
        case SYS_GRAPHICS_GEc:
            ret = (uint64_t)get_buffer_height(a2);
            break;
        case SYS_GRAPHICS_GEd:
            ret = (uint64_t)get_buffer_pitch(a2);
            break;
        case SYS_GRAPHICS_GEe:
            ret = (uint64_t)get_buffer_bpp(a2);
            break;
        case SYS_GRAPHICS_SET:
            set_current_screen(a2);
            break;
        case SYS_GRAPHICS_UPT:
            draw_screen_framebuffer();
            break;
    }

    //set_cr3(old_cr3);
    //asm volatile ("sti");

    return ret;
}


uint64_t syscall_sub_sbrk(uint64_t increment)
{
    uint64_t old_brk = currentProgram->heap_brk;

    if (increment == 0)
        return old_brk;

    uint64_t new_brk = old_brk + increment;

    uint64_t new_mapped_end = (new_brk + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    while (currentProgram->heap_mapped_end < new_mapped_end)
    {
        uint64_t phys = alloc_page();
        if (!phys)
            return (uint64_t)-1;
        map_page(currentProgram->heap_mapped_end, phys, PAGE_WRITE | PAGE_USER);
        currentProgram->heap_mapped_end += PAGE_SIZE;
    }
    // if (increment < 0): shrink instead

    currentProgram->heap_brk = new_brk;
    return old_brk;
}

uint64_t syscall_sub_share_memory(uint64_t size, uint64_t malloc_ptr, program_t* target)
{
    if (!(currentProgram->capabilities & CAP_DRIVER))
        return 0;

    if (!size || !target)
        return 0;

    if (malloc_ptr & (PAGE_SIZE - 1))
        return 0;

    uint64_t* target_pml4 = (uint64_t*)(KERNEL_virtualBase + target->cr3);
    uint64_t pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint64_t base = target->shared_next;

    for (uint64_t i = 0; i < pages; i++)
    {
        uint64_t phys = getPhysicalAddress(malloc_ptr + i * PAGE_SIZE); // driver's own space
        map_page_in(target_pml4, base + i * PAGE_SIZE, phys, PAGE_WRITE | PAGE_USER);
    }

    target->shared_next += pages * PAGE_SIZE;
    return base;
}

static void mail_put(program_mailbox* m, const uint8_t* src, uint64_t n)
{
    for (uint64_t i = 0; i < n; i++) {
        m->mail[m->mailEnd] = src[i];
        m->mailEnd = (m->mailEnd + 1) % sizeof(m->mail);
    }
    m->mailBytes += n;
}

static void mail_get(program_mailbox* m, uint8_t* dst, uint64_t n)
{
    for (uint64_t i = 0; i < n; i++) {
        dst[i] = m->mail[m->mailRead];
        m->mailRead = (m->mailRead + 1) % sizeof(m->mail);
    }
    m->mailBytes -= n;
}

void syscall_sub_sendmail(program_t* target, uint64_t size, uint8_t* data)
{
    if (!size || size > MAIL_SIZE)
        return;

    asm volatile ("cli");
    program_mailbox* dm = target->mailbox;
    uint64_t total = size + sizeof(uint64_t);

    if (total <= sizeof(dm->mail) - dm->mailBytes) {   // else: drop
        mail_put(dm, (uint8_t*)&size, sizeof(uint64_t));
        mail_put(dm, data, size);
        dm->inboxCount++;
    }
    asm volatile ("sti");
}

uint64_t syscall_sub_readmail(uint8_t* buffer)
{
    asm volatile ("cli");
    program_mailbox* cm = currentProgram->mailbox;
    uint64_t size = 0;

    if (cm->inboxCount) {
        mail_get(cm, (uint8_t*)&size, sizeof(uint64_t));
        mail_get(cm, buffer, size);
        cm->inboxCount--;
    }
    asm volatile ("sti");
    return size;
}


uint64_t syscall_sub_fileinspect(uint64_t mode, inode_t* inode, uint64_t index, char* namebuffer)
{
    if (!inode)
        return 0;

    switch (mode) {
        case SYS_FILEINSPCT_ISFOLDER:
            return inode_getFlags(inode, INODE_FLAG_FOLDER);
        case SYS_FILEINSPCT_CHILDREN:
            return inode_getFlags(inode, INODE_FLAG_FOLDER) ? inode->modified : 0;
        case SYS_FILEINSPCT_CINDEX:
            return (uint64_t)get_file_from_index(inode, index, namebuffer);
        case SYS_FILEINSPCT_SIZE:
            return inode->size;
    }
}


uint64_t syscall_dispatch(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3)
{
    //printf("syscall %d %d %d %d\n", num, a1, a2, a3);

    //debug_putc('$');

    switch (num) {
        case SYS_PUTC:
            oputc((char)a1);
            return 0;
        case SYS_DEBUG_PUTC:
            debug_putc((char)a1);
            return 0;
        case SYS_GETCHAR:
            return (uint64_t)kgetchar();
        case SYS_EXIT:
            do_process_exit((int)a1);   // see below — this one doesn't return normally
            return 0;                   // unreachable
        case SYS_DELAY:
            currentProgram->wake_tick = ticks + (a1 * TIMER_HZ + 999) / 1000;
            while (ticks < currentProgram->wake_tick)
                hlt;
            return 0;
        case SYS_GRAPHICS:
            return syscall_sub_framebuffer(a1, a2, a3);
        case SYS_GETDRIVER:
            if (!a1)
                return (uint64_t)currentProgram;
            return (uint64_t)get_driver((char*)a1);
        case SYS_GETPROGRAM:
            if (a1 >= masterCount)
                return 0;

            program_info_t info;
            program_t* src = &masterArray[a1];
            memset(&info, 0, sizeof(info));
            strncpy(info.name, src->name, sizeof(info.name) - 1);
            info.id = src->id;
            info.priority = src->priority;
            info.alive = src->alive;

            if (!info.name[0])
                return 0;

            void* dst = (void*)a2;   // caller-supplied buffer, see below
            if (!copy_to_user(dst, &info, sizeof(info)))
                return 0;

            return 1;
        case SYS_GETNPROG:
            return masterCount;
        case SYS_SBRK:
            return syscall_sub_sbrk(a1);
        case SYS_MAPPROG:
            return syscall_sub_share_memory(a1, a2, (program_t*)a3);
        case SYS_SEND:
            syscall_sub_sendmail((program_t*)a1, a2, (uint8_t*)a3);
            return 0;
        case SYS_RECV:
            return syscall_sub_readmail((uint8_t*)a1);
        case SYS_GETFILE:
            return (uint64_t)get_file(NULL, (char*)a1);
        case SYS_FREAD:
            return inode_read((inode_t*)a1, 0, a2, (void*)a3);
        case SYS_GETMOUSE: {
            mouse_state_t m = get_mouse_state();   // your existing kernel-side function

            mouse_state_t info;
            info.x = m.x;
            info.y = m.y;
            info.left = m.left;
            info.right = m.right;
            info.middle = m.middle;
            info.left_pressed_edge = m.left_pressed_edge;
            info.left_edge = m.left_edge;

            return copy_to_user((void*)a1, &info, sizeof(info));
        }
        case SYS_CHECKALIVE:
            return ((program_t*)(a1))->alive;
        case SYS_GETTICKS:
            return getticks();
        case SYS_FILEINSPCT:
            return syscall_sub_fileinspect(a1, (inode_t*)a2, 0, 0);
        case SYS_FOLDERINDEX:
            return syscall_sub_fileinspect(SYS_FILEINSPCT_CINDEX, (inode_t*)a1, a2, (char*)a3);
        case SYS_SPAWN:
            switch (a1) {
                case SYS_SPAWN_ABSOLUTE:
                    inode_t* inode = get_file(NULL, (char*)a2);
                    if (inode)
                        create_program(inode, (char*)a2);
            }
            return 0;
        default:
            return (uint64_t)-1;
    }
}