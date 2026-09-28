BITS 64

extern kernel_main

extern KERNEL_virtualBase;
extern KERNEL_virtualAddr;

extern bss_start
extern bss_end

global gdt_info
gdt_info:
    dw 0            ; 0 (2)
    dq 0            ; 2 (8)
    dw 0            ; 10 (2)

section .text

%include "src/kernel/idt.asm"
%include "src/kernel/disk.asm"

; MARK: Constants

; -- kernel pointers --
KERNEL_VIRT_BASE equ 0xFFFFFFFF80000000
KERNEL_LOAD_ADDR equ 0x00010000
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

str_hello db 'switching over to C...'
str_hello_len dw $-str_hello

str_intrp db 'A Fatal Error has Occurred!'
str_intrp_len dw $-str_intrp


; MARK: Entrypoint
; currently around 0xffffffff800082a3
section .text.entry
global Kernel_entrypoint
global putc
global print
global clear_screen
global newline
global scroll_screen
global set_text_colour

Kernel_entrypoint:
; On entry, rdi and rsi contain memory information collection from stage2
; rdx is the number of sectors that the kernel takes up
    push rdi    ; pushing them to the stack here so they are ready as inputs for kernel_main
    push rsi    ; without worrying about the registers being overwritten
    push rdx
    push r8

    mov al, 'K'
    call debug_putc

    mov qword [KERNEL_virtualAddr], KERNEL_VIRT_ADDR
    mov qword [KERNEL_virtualBase], KERNEL_VIRT_BASE

    sgdt [gdt_info]
    str ax
    mov word [gdt_info + 10], ax

    cli

    ; load IDT
    call init_idt

    ; enable IRQs and interrupts
    in  al, 0x21       ; master PIC data port
    and al, 0xF8       ; clear bit 0 and 1
    out 0x21, al

    in al, 0xA1
    and al, 0xEF
    out 0xA1, al
    sti

    ; Configure PIT
    mov al, 0x36
    out 0x43, al
    mov ax, 2386   ; 1,193,182hz / n = x ms interval (1193 = 1ms, 2386 = 2ms, 11932 = 10ms)
    out 0x40, al
    mov al, ah
    out 0x40, al

    ; Switch over to C
    call clear_screen
    lea rdi, [rel str_hello]
    movzx rsi, word [str_hello_len]
    call print
    call newline


    pop rcx
    pop rdx
    pop rsi
    pop rdi
    and rsp, -16
    call kernel_main

    .halt: hlt
    jmp .halt


; MARK: VGA Output
putc:
; PUTC
; print a single character to the screen
; RDI = character
    push rax

    test rdi, rdi
    je .done

    mov al, dil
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

    mov ax, word [text_h]
    cmp word [cursor_y], ax
    jb .done

    call scroll_screen
    mov ax, word [text_h]
    dec ax
    mov word [cursor_y], ax

    .done:
    pop rax
    ret


putx:
; rdi = 8-bit hex value
    push rdi
    push rbx
    mov rbx, rdi

    mov dil, '0'
    call putc
    mov dil, 'x'
    call putc

    mov rdi, rbx

    mov bl, dil
    shr dil, 4              ; AL = high nibble
    movzx rdi, dil
    mov dil, [HEXTABLE + rdi]
    call putc

    mov dil, bl
    and dil, 0x0F            ; AL = low nibble
    movzx rdi, dil
    mov dil, [HEXTABLE + rdi]
    call putc

    pop rbx
    pop rdi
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


global cursor_return
cursor_return:
; moves the cursor back to the beginning of the current line
    mov word [cursor_x], 0
    ret

global clear_line
clear_line:
    push rax
    push rsi
    push rdi
    ;push ecx

    movzx rsi, word [text_w]
    movzx rdi, word [cursor_y]
    dec rdi
    imul rdi, rsi
    shl rdi, 1
    add rdi, VRAM
    xor rax, rax
    movzx ecx, word [text_w]
    rep stosw

    ;pop ecx
    pop rdi
    pop rsi
    pop rax
    ret


global get_cursor_pos
get_cursor_pos:
    xor rax, rax
    mov ax, word [cursor_x]
    shl eax, 16
    mov ax, word [cursor_y]
    ret


global set_cursor_pos
set_cursor_pos:
;   dil: x
;   sil: y
    push rax
    push rdx
    push rbx

    xor rax, rax
    xor rdx, rdx

    add rax, rsi
    mul word [text_w]
    add rax, rdi
    mov rbx, rax

    mov dx, 0x3D4
    mov al, 0x0E
    out dx, al

    mov rax, rbx
    shr rax, 8
    mov dx, 0x3D5
    out dx, al

    mov dx, 0x3D4
    mov al, 0x0F
    out dx, al

    mov rax, rbx
    mov dx, 0x3D5
    out dx, al

    pop rbx
    pop rdx
    pop rax
    ret



print:
; prints a full string of text
; rdi - string pointer
; rsi - length
    push rdi
    push rax
    push rcx

    mov rax, rdi
    mov rcx, rsi
    .loop:
        mov dil, [rax]
        call putc
        inc rax
        loop .loop

    pop rcx
    pop rax
    pop rdi
    ret


clear_screen:
; attempts to clear the full screen (based on text width and height)

    push rdi
    push rax
    push rcx

    mov rdi, VRAM
    xor rax, rax
    xor rcx, rcx
    movzx rax, word [text_w]
    movzx rcx, word [text_h]
    mul rcx
    mov rcx, rax
    xor rax, rax    ; ax 0x0000 = 00:0:0 = space + black + n/a
    rep stosw

    pop rcx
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


set_text_colour:
; RDI - colour
    mov [text_col], dil
    ret


global test_task2
test_task2:
    cli


; C declaration: void flush_tss(void);
global flush_tss
flush_tss:
	mov ax, (5 * 8) | 0 ; fifth 8-byte selector, symbolically OR-ed with 0 to set the RPL (requested privilege level).
	ltr ax
	ret


extern finish_exit
global finish_exit_switcher
finish_exit_switcher:
; rdi = kstack
; rsi = ustack
; rdx = pcount
; rcx = apage
; r8 = tempstack
    mov rsp, r8
    mov rbp, r8
    jmp finish_exit


HALT:
    .halt: hlt
    jmp .halt


debug_putc:
; al = character
    out 0xE9, al
    ret

debug_print:
; si = pointer to null-terminated string
    push ax
.loop:
    lodsb
    test al, al
    jz .done
    out 0xE9, al
    jmp .loop
.done:
    pop ax
    ret
