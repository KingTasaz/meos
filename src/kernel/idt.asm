BITS 64

align 16
idt:
    times 16*16 db 0
idt_end:


idt_descriptor:
    dw 0
    dq 0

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

    ; create descriptor
    mov word [idt_descriptor], idt_end - idt - 1
    mov rax, rbx
    mov qword [idt_descriptor + 2], rax
    cli
    lidt [idt_descriptor]
    
    ret
    

; ----- Handlers -----

divide_by_zero:
    cli

    mov rdi, VRAM
    mov rax, 0x1F3A1F4F1F52
    mov [rdi], rax

.halt:
    hlt
    jmp .halt