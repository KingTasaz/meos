BITS 64

extern keyboard_IRQ_handler

align 16
idt:
    times 16*256 db 0
idt_end:


idt_descriptor:
    dw 0
    dq 0

; MARK: Entries
set_idt_entry:
    ; RDI = vector
    ; RSI = handler
    ; modifies: rax, rbx

    imul rdi, 16
    lea rbx, [idt + rdi]

    mov word [rbx + 0], si
    mov word [rbx + 2], CODE_SEL
    mov byte [rbx + 4], 0
    mov byte [rbx + 5], 0x8E

    mov rax, rsi
    shr rax, 16
    mov word [rbx + 6], ax

    shr rax, 16
    mov dword [rbx + 8], eax

    mov dword [rbx + 12], 0

    ret


set_idt_entry_user:
    ; same as set_idt_entry but access byte is 0xEE (P=1, DPL=3, type=0xE) instead of 0x8E (DPL=0)
    imul rdi, 16
    lea rbx, [idt + rdi]
    mov word [rbx + 0], si
    mov word [rbx + 2], CODE_SEL
    mov byte [rbx + 4], 0
    mov byte [rbx + 5], 0xEE
    mov rax, rsi
    shr rax, 16
    mov word [rbx + 6], ax
    shr rax, 16
    mov dword [rbx + 8], eax
    mov dword [rbx + 12], 0
    ret


; ----- IDT Setup -----
init_idt:
    ; -- Fatal --
    mov rdi, 0
    mov rsi, fdivide_by_zero
    call set_idt_entry

    mov rdi, 1
    mov rsi, fdebug
    call set_idt_entry

    mov rdi, 2
    mov rsi, fnmi
    call set_idt_entry

    mov rdi, 3
    mov rsi, fbreakpoint
    call set_idt_entry

    mov rdi, 4
    mov rsi, foverflow
    call set_idt_entry

    mov rdi, 5
    mov rsi, fbound
    call set_idt_entry

    mov rdi, 6
    mov rsi, fopcode
    call set_idt_entry

    mov rdi, 7
    mov rsi, fnomath
    call set_idt_entry

    mov rdi, 8
    mov rsi, fdouble
    call set_idt_entry

    mov rdi, 9
    mov rsi, foverrun
    call set_idt_entry

    mov rdi, 10
    mov rsi, ftss
    call set_idt_entry

    mov rdi, 11
    mov rsi, fnoseg
    call set_idt_entry

    mov rdi, 12
    mov rsi, fstackseg
    call set_idt_entry

    mov rdi, 13
    mov rsi, fgeneral
    call set_idt_entry

    mov rdi, 14
    mov rsi, fpagefault
    call set_idt_entry

    ;; skip 15 (intel reserved)

    mov rdi, 16
    mov rsi, funhandle_noerrcode
    call set_idt_entry

    mov rdi, 17
    mov rsi, funhandle
    call set_idt_entry

    mov rdi, 18
    mov rsi, funhandle_noerrcode
    call set_idt_entry

    mov rdi, 19
    mov rsi, funhandle_noerrcode
    call set_idt_entry

    mov rdi, 20
    mov rsi, funhandle_noerrcode
    call set_idt_entry

    mov rdi, 21
    mov rsi, funhandle
    call set_idt_entry

    ; -- Keyboard --
    mov rdi, 0x20
    mov rsi, PIC_RTC
    call set_idt_entry

    mov rdi, 33
    mov rsi, keyboard_handler
    call set_idt_entry

    mov rdi, 44
    mov rsi, mouse_handler
    call set_idt_entry


    ; -- Syscalls --
    mov rdi, 0x80
    mov rsi, isr_syscall
    call set_idt_entry_user


    ; create descriptor
    mov word [idt_descriptor], idt_end - idt - 1
    lea rax, [rel idt]
    mov qword [idt_descriptor + 2], rax
    cli
    lidt [idt_descriptor]
    
    ret
    

; MARK: Callbacks
; ----- Handlers -----
extern faultHandler_divideError
fdivide_by_zero:                         ;; 0x00
    cli
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_divideError
    jmp HALT


extern faultHandler_debug
fdebug:                         ;; 0x01
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_debug
    jmp HALT


extern faultHandler_nmi
fnmi:                         ;; 0x02
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_nmi
    jmp HALT


extern faultHandler_breakpoint
fbreakpoint:                         ;; 0x03
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_breakpoint
    jmp HALT


extern faultHandler_overflow
foverflow:                         ;; 0x04
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_overflow
    jmp HALT


extern faultHandler_bound
fbound:                         ;; 0x05
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_bound
    jmp HALT


extern faultHandler_opcode
fopcode:                         ;; 0x06
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_opcode
    jmp HALT


extern faultHandler_nomath
fnomath:                         ;; 0x07
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_nomath
    jmp HALT


extern faultHandler_doublefault
fdouble:                         ;; 0x08
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov rdi, rsp
    call faultHandler_doublefault
    jmp HALT


extern faultHandler_overrun
foverrun:                         ;; 0x09
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_overrun
    jmp HALT


extern faultHandler_tss
ftss:                         ;; 0x0A
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov rdi, rsp
    call faultHandler_tss
    jmp HALT


extern faultHandler_noseg
fnoseg:                         ;; 0x0B
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov rdi, rsp
    call faultHandler_noseg
    jmp HALT


extern faultHandler_stackseg
fstackseg:                         ;; 0x0C
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov rdi, rsp
    call faultHandler_stackseg
    jmp HALT


extern faultHandler_general
fgeneral:                         ;; 0x0D
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov rdi, rsp
    call faultHandler_general
    jmp HALT


extern faultHandler_pagefault
fpagefault:                              ;; 0x0E
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov rdi, rsp
    call faultHandler_pagefault
    jmp HALT


extern faultHandler_unhandledfault
funhandle_noerrcode:
    xor rax, rax
    push rax
funhandle:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    cli
    mov rdi, rsp
    call faultHandler_unhandledfault
    jmp HALT





; ----- PIC interrupts -----
global switch_to_task
switch_to_task:
; rdi = saved rsp (pointing at an interrupt_frame_t)
    mov rsp, rdi

    mov ax, (4 * 8) | 3
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rbx
    pop rdx
    pop rcx
    pop rax
    iretq


extern tick
extern helper
PIC_RTC:    ; timer
    push rax
    push rcx
    push rdx
    push rbx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov ax, 0x10
    mov ds, ax
    mov es, ax

    mov rdi, rsp
    call tick
    ; mov rsp, rax

    mov rdi, rax

    mov al, 0x20
    out 0x20, al

    jmp switch_to_task


keyboard_handler:
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11

    mov ax, 0x10
    mov ds, ax
    mov es, ax

    in al, 0x60
    mov dil, al
    call keyboard_IRQ_handler

    mov al, 0x20
    out 0x20, al

    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    iretq


extern mouse_irq_handler
mouse_handler:
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11

    mov ax, 0x10
    mov ds, ax
    mov es, ax

    in al, 0x60
    mov dil, al
    call mouse_irq_handler

    mov al, 0x20
    out 0xA0, al
    out 0x20, al

    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    iretq



global jump_usermode
jump_usermode:
;   rdi - function address
;   rsi - stack address
;   rdi - args pointer
    mov rcx, rdx

    mov ax, (4 * 8) | 3     ; ring 3 data, bottom 2 bits set sets for ring 3
    mov dx, ax
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    mov rdx, rcx

    ; set up iretq stack
    push (4 * 8) | 3
    push rsi
    pushf
    push (3 * 8) | 3
    push rdi

    mov rdi, rdx

    iretq


global isr_syscall
extern syscall_dispatch
isr_syscall:
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11

    mov r8, rdi
    mov r9, rsi
    mov r10, rdx
    mov rdi, rax      ; syscall number
    mov rsi, r8
    mov rdx, r9
    mov rcx, r10

    push ax
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    pop ax

    sti ; re-enable interrupts (so kgetchar and other things work)

    call syscall_dispatch
    mov [rsp + 8*8], rax

    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    iretq


; MARK: Kernel Context
global save_context
save_context:
    mov [rdi+0],  rbx
    mov [rdi+8],  rbp
    mov [rdi+16], r12
    mov [rdi+24], r13
    mov [rdi+32], r14
    mov [rdi+40], r15
    mov rax, [rsp]
    mov [rdi+64], rax
    lea rax, [rsp+8]
    mov [rdi+48], rax
    pushfq
    pop rax
    mov [rdi+56], rax
    xor rax, rax
    ret

global restore_context
restore_context:
    mov rbx, [rdi+0]
    mov rbp, [rdi+8]
    mov r12, [rdi+16]
    mov r13, [rdi+24]
    mov r14, [rdi+32]
    mov r15, [rdi+40]
    mov rax, [rdi+56]
    mov rcx, [rdi+64]
    mov rsp, [rdi+48]
    push rax
    popfq
    mov rax, rsi
    jmp rcx

