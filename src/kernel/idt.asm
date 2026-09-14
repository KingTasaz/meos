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
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_debug
    jmp HALT


extern faultHandler_nmi
fnmi:                         ;; 0x02
    cli
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_nmi
    jmp HALT


extern faultHandler_breakpoint
fbreakpoint:                         ;; 0x03
    cli
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_breakpoint
    jmp HALT


extern faultHandler_overflow
foverflow:                         ;; 0x04
    cli
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_overflow
    jmp HALT


extern faultHandler_bound
fbound:                         ;; 0x05
    cli
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_bound
    jmp HALT


extern faultHandler_opcode
fopcode:                         ;; 0x06
    cli
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_opcode
    jmp HALT


extern faultHandler_nomath
fnomath:                         ;; 0x07
    cli
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_nomath
    jmp HALT


extern faultHandler_doublefault
fdouble:                         ;; 0x08
    cli
    mov rdi, rsp
    call faultHandler_doublefault
    jmp HALT


extern faultHandler_overrun
foverrun:                         ;; 0x09
    cli
    xor rax, rax
    push rax
    mov rdi, rsp
    call faultHandler_overrun
    jmp HALT


extern faultHandler_tss
ftss:                         ;; 0x0A
    cli
    mov rdi, rsp
    call faultHandler_tss
    jmp HALT


extern faultHandler_noseg
fnoseg:                         ;; 0x0B
    cli
    mov rdi, rsp
    call faultHandler_noseg
    jmp HALT


extern faultHandler_stackseg
fstackseg:                         ;; 0x0C
    cli
    mov rdi, rsp
    call faultHandler_stackseg
    jmp HALT


extern faultHandler_general
fgeneral:                         ;; 0x0D
    cli
    mov rdi, rsp
    call faultHandler_general
    jmp HALT


extern faultHandler_pagefault
fpagefault:                              ;; 0x0E
    cli
    mov rdi, rsp
    call faultHandler_pagefault
    jmp HALT


extern faultHandler_unhandledfault
funhandle_noerrcode:
    xor rax, rax
    push rax
funhandle:
    cli
    mov rdi, rsp
    call faultHandler_unhandledfault
    jmp HALT





; ----- PIC interrupts -----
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

    mov rdi, rsp
    call tick
    mov rsp, rax

    mov rdi, rax
    ;call helper

scheduler_before_restore:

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

    mov al, 0x20
    out 0x20, al
    
    pop rax
    iretq


keyboard_handler:
    in al, 0x60     ; scancode

    mov dil, al     ; assuming that rdi is saved on iqr entry
    call keyboard_IRQ_handler

    mov al, 0x20
    out 0x20, al    ; end of input
    iretq
