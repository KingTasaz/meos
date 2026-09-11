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
text_h dw 25
text_col db 0x0F    ; white

; -- strings --
str_hello_len dw 5
str_hello db 'Hello'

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

    call clear_screen

    lea rbx, [rel str_hello]
    movzx ecx, word [str_hello_len]
    call print

    .halt: hlt
    jmp .halt


putc:
; PUTC
; print a single character to the screen
; al = character
    push rax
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
    pop rax
    ret

    .newline:
    mov word [cursor_x], 0
    inc word [cursor_y]
    pop rax
    ret


newline:
; moves the cursor to the next line (\r\n)
    mov word [cursor_x], 0
    inc word [cursor_y]
    ret

print:
; prints a full string of text
; rbx - string pointer
; ecx - length
    push rax
    .loop:
        mov al, [rbx]
        call putc
        inc rbx
        loop .loop
    pop rax
    ret



clear_screen:
; attempts to clear the full screen (based on text width and height)
; modifies: ecx

    push rdi
    push rax

    mov rdi, VRAM
    xor rax, rax
    xor ecx, ecx
    movzx rax, word [text_w]
    movzx ecx, word [text_h]
    mul ecx
    mov ecx, eax
    xor rax, rax    ; ax 0x0000 = 00:0:0 = space + black + n/a
    rep stosw

    pop rax
    pop rdi
    ret


HALT:
    .halt: hlt
    jmp .halt
