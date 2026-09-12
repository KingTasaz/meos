BITS 64

extern keyboard_IRQ_handler
extern ticks

align 16
idt:
    times 16*64 db 0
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
    mov rsi, divide_by_zero
    call set_idt_entry

    mov rdi, 1
    mov rsi, generic_error
    call set_idt_entry
    mov rdi, 2
    call set_idt_entry

    mov rdi, 3
    mov rsi, breakpoint
    call set_idt_entry

    mov rdi, 4
    mov rsi, generic_error
    call set_idt_entry
    mov rdi, 5
    call set_idt_entry

    mov rdi, 6
    mov rsi, invalid_opcode
    call set_idt_entry

    mov rdi, 7
    mov rsi, generic_error
    call set_idt_entry
    mov rdi, 8
    call set_idt_entry
    mov rdi, 9
    call set_idt_entry
    mov rdi, 10
    call set_idt_entry
    mov rdi, 11
    call set_idt_entry
    mov rdi, 12
    call set_idt_entry
    mov rdi, 13
    call set_idt_entry

    mov rdi, 14
    mov rsi, pagefault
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
intrp_prep:
    call clear_screen
    mov bl, byte [col_error]
    mov byte [text_col], bl
    lea rdi, [rel str_intrp]
    movzx rsi, word [str_intrp_len]
    call print
    call newline
    call newline
    ret


errstr_divzero db `#DE (0)\nAttempted to divide by zero >:(`
errstr_divzero_len dw $-errstr_divzero
divide_by_zero:
    cli
    
    call intrp_prep

    lea rdi, [rel errstr_divzero]
    movzx rsi, word [errstr_divzero_len]
    call print

    jmp HALT
Forcefail_div_zero:
    xor rdx, rdx
    mov rax, 123
    div rdx
    jmp HALT


errstr_generic db `#?? (?)\nAn unknown error has occured`
errstr_generic_len dw $-errstr_generic
generic_error:
    cli
    call intrp_prep
    lea rdi, [rel errstr_generic]
    movzx rsi, word [errstr_generic_len]
    call print
    jmp HALT


errstr_invop db `#UD (6)\nInvalid Opcode`
errstr_invop_len dw $-errstr_invop
invalid_opcode:
    cli
    call intrp_prep
    lea rdi, [rel errstr_invop]
    movzx rsi, word [errstr_invop_len]
    call print
    jmp HALT
Forcefail_invop:
    ud2
    jmp HALT


errstr_breakpoint db `#BP (3)\nBreakpoint`
errstr_breakpoint_len dw $-errstr_breakpoint
breakpoint:
    cli
    call intrp_prep
    lea rdi, [rel errstr_breakpoint]
    movzx rsi, word [errstr_breakpoint_len]
    call print
    jmp HALT
Forcefail_breakpoint:
    int3
    jmp HALT


errstr_pagefault db `#PF (14)\nPage Fault! Attempted to access an unmapped memory address`
errstr_pagefault_len dw $-errstr_pagefault
pagefault:
    cli
    call intrp_prep
    lea rdi, [rel errstr_pagefault]
    movzx rsi, word [errstr_pagefault_len]
    call print
    jmp HALT
Forcefail_pagefault:
    mov rax, [0x12345678]   ; this is probably unmapped, otherwise os just halts
    jmp HALT


PIC_RTC:    ; idk what this does
    inc qword [ticks]
    mov al, 0x20
    out 0x20, al
    iretq


keyboard_handler:
    in al, 0x60     ; scancode

    mov dil, al     ; assuming that rdi is saved on iqr entry
    call keyboard_IRQ_handler

    mov al, 0x20
    out 0x20, al    ; end of input
    iretq
