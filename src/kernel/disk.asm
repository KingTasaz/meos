BITS 64

global outb
outb:
;   dil data
;   si pin
    push rax
    push rdx

    mov al, dil
    mov dx, si

    out dx, al

    pop rdx
    pop rax
    ret

global outw
outw:
;   di data
;   si pin
    push rax
    push rdx

    mov ax, di
    mov dx, si

    out dx, ax

    pop rdx
    pop rax
    ret

global inw
inw:
;   di pin
    push rdx
    xor rax, rax
    mov dx, di
    in ax, dx
    pop rdx
    ret

global inb
inb:
;    di pin
    push rdx
    xor rax, rax
    mov dx, di
    in al, dx
    pop rdx
    ret