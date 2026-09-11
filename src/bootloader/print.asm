BITS 16

newline dw 2
db 13,10    ; \r\n

stage1_message dw 17
db 'Stage 1 finished.'


Real_mode_print:
; Prints a string
; -----
; si low: num characters
; si high: string address

    push ax
    push cx
    push si

    mov cx, word [si]
    add si, 2

    .string_loop:
        lodsb
        mov ah, 0eh ; note: is this supposed to be 0xeh?
        int 10h
        loop .string_loop, cx

    pop si
    pop cx
    pop ax
    ret


Real_mode_println:
; Prints a string with a newline
; -----
; si low: num characters
; si high: string address

    push si
    call Real_mode_print
    mov si, newline
    call Real_mode_print
    pop si
    ret
