BITS 16

; disk.asm is for reading disk sectors (loading them into ram)

disk db 0x80

disk_error_message dw 11
db 'Disk Error!'

DAP:
                db 0x10 ; packet size
                db 0    ; always 0
.num_sectors:   dw 127  ; num sectors to load
.buf_offset:    dw 0x0  ; offset of target buffer
.buf_segment:   dw 0x0  ; segment of target buffer
.LBA_lower:     dd 0x0  ; lower 32b of 48b starting LBA
.LBA_upper:     dd 0x0  ; upper 32b  "  "   "


Real_mode_disk_read:
; Load disk sectors into memory (int 13h, function code 42h)
; ------
; ax: start sector
; cx: num sectors
; bx: offset of buffer
; dx: segment of buffer

    .start:
    cmp cx, 127
    jbe .good_size
    pusha
    mov cx, 127
    call Real_mode_disk_read
    popa
    add eax, 127
    add dx, 127 * 512 / 16
    sub cx, 127
    jmp .start

    .good_size:
    mov [DAP.LBA_lower], ax
    mov [DAP.num_sectors], cx
    mov [DAP.buf_segment], dx
    mov [DAP.buf_offset], bx
    mov dl, [disk]
    mov si, DAP
    mov ah, 0x42
    int 0x13
    jc .print_error
    ret

    .print_error:
    mov si, disk_error_message
    call Real_mode_println

    .halt: hlt
    jmp .halt  ; cannot recover from disk error