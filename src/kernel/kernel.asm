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

col_white db 0x0F
col_error db 0x04

; -- strings --
HEXTABLE:
    db '0123456789ABCDEF'

str_hello_len dw 5
str_hello db 'Hello'

str_intrp db 'An unrecoverable error occured!'
str_intrp_len dw $-str_intrp ;31

; MARK: Entrypoint
; currently around 0xffffffff800082a3
section .text.entry
global Kernel_entrypoint

Kernel_entrypoint:
    cli

    ; load IDT
    call init_idt

    ; enable IRQs and interrupts
    in  al, 0x21       ; master PIC data port
    and al, 0xFD       ; clear bit 1
    out 0x21, al
    sti

    ;jmp HALT

    call clear_screen

    lea rbx, [rel str_hello]
    movzx ecx, word [str_hello_len]
    call print

    mov al, 0xaa
    call putx

    .halt: hlt
    jmp .halt


; MARK: VGA Output
putc:
; PUTC
; print a single character to the screen
; al = character
    push rax

    cmp al, `\n`
    jz .newline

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


putx:
; AL = 8-bit hex value

    push rax

    mov al, '0'
    call putc
    mov al, 'x'
    call putc

    pop rax
    push rax
    push rbx

    mov bl, al
    shr al, 4              ; AL = high nibble
    movzx rax, al
    mov al, [HEXTABLE + rax]
    call putc

    mov al, bl
    and al, 0x0F            ; AL = low nibble
    movzx rax, al
    mov al, [HEXTABLE + rax]
    call putc

    pop rbx
    pop rax
    ret


newline:
; moves the cursor to the next line (\r\n)
    mov word [cursor_x], 0
    inc word [cursor_y]

    push rax
    mov ax, [cursor_y]
    cmp ax, word [text_h]
    jb .done
    call scroll_screen
    dec word [cursor_y]
    .done:
    pop rax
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

    mov word [cursor_x], 0
    mov word [cursor_y], 0

    ret


scroll_screen:
    push rsi
    push rdi
    push rcx
    push rax

    movzx rsi, word [text_w]
    movzx rcx, word [text_h]
    dec rcx
    imul rcx, rsi
    shl rsi, 1                  ; x2 cuz each char is 2 bytes
    add rsi, VRAM               ; row 1
    mov rdi, VRAM               ; row 0
    rep movsw

    ; clear last row
    movzx rsi, word [text_w]
    movzx rdi, word [text_h]
    dec rdi
    imul rdi, rsi
    shl rdi, 1
    add rdi, VRAM
    xor rax, rax
    movzx ecx, word [text_w]
    rep stosw

    pop rax
    pop rcx
    pop rdi
    pop rsi

    ret    



HALT:
    .halt: hlt
    jmp .halt
