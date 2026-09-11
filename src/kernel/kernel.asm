BITS 64

section .text

%include "src/kernel/idt.asm"

; MARK: Constants

; -- kernel pointers --
KERNEL_VIRT_BASE equ 0xFFFFFFFF80000000
KERNEL_LOAD_ADDR equ 0x00090000
KERNEL_VIRT_ADDR equ KERNEL_VIRT_BASE + KERNEL_LOAD_ADDR

CODE_SEL equ 8
DATA_SEL equ 16

; -- screen data --
VRAM equ KERNEL_VIRT_BASE + 0xB8000
cursor_x dw 0
cursor_y dw 0
text_w dw 80
test_h dw 25
text_col db 0x0F    ; white

; MARK: Entrypoint
; currently around 0xffffffff800082a3
section .text.entry
global Kernel_entrypoint

Kernel_entrypoint:
    cli

    ; load IDT
    call init_idt

    ;jmp HALT

    ; trigger divide by 0
    ;xor rdx, rdx
    ;mov rax, 123
    ;div rdx

    mov al, "N"
    call putc

    .halt: hlt
    jmp .halt


putc:
; PUTC
; print a single character to the screen
; al = character
    mov ah, byte [text_col]

    push rbx
    push rcx
    push rdi

    xor rbx, rbx
    mov bx, [cursor_y]
    movzx rcx, word [text_w]
    imul rbx, rcx
    movzx rcx, word [cursor_x]
    add rbx, rcx
    shl rbx, 1

    mov rdi, VRAM
    add rdi, rbx
    mov [rdi], ax

    pop rdi
    pop rcx

    inc word [cursor_x]
    mov bx, word [text_w]
    cmp word [cursor_x], bx
    
    pop rbx
    je .newline
    ret

    .newline:
    mov word [cursor_x], 0
    inc word [cursor_y]
    ret


HALT:
    .halt: hlt
    jmp .halt
