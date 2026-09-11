BITS 64

align 16
idt:
    times 16*16 db 0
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
    mov rdi, 0
    mov rsi, divide_by_zero
    call set_idt_entry

    mov rdi, 6
    mov rsi, invalid_opcode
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
    lea rbx, [rel str_intrp]
    movzx ecx, word [str_intrp_len]
    call print
    call newline
    call newline
    ret


errstr_divzero db `#DE (0)\nAttempted to divide by zero >:(`
errstr_divzero_len dw $-errstr_divzero
divide_by_zero:
    cli
    
    call intrp_prep

    lea rbx, [rel errstr_divzero]
    movzx ecx, word [errstr_divzero_len]
    call print

    jmp HALT
Forcefail_div_zero:
    xor rdx, rdx
    mov rax, 123
    div rdx
    jmp HALT



errstr_invop db `#UD (6)\nInvalid Opcode`
errstr_invop_len dw $-errstr_invop
invalid_opcode:
    cli
    call intrp_prep
    lea rbx, [rel errstr_invop]
    movzx ecx, word [errstr_invop_len]
    call print
    jmp HALT
Forcefail_invop:
    ud2
    jmp HALT