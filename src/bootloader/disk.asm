BITS 16

; disk.asm is for reading disk sectors (loading them into RAM)

disk db 0x80

disk_error_message dw 11
db 'Disk Error!'


; Disk Address Packet
;
; BIOS INT 13h AH=42h uses this structure to know:
;
;   .num_sectors  = how many sectors to read
;   .buf_offset   = offset of destination buffer
;   .buf_segment  = segment of destination buffer
;   .LBA_lower    = starting disk sector
;   .LBA_upper    = upper 32 bits of LBA (we don't need these yet)

DAP:
    db 0x10              ; packet size
    db 0                 ; reserved
.num_sectors:
    dw 0
.buf_offset:
    dw 0
.buf_segment:
    dw 0
.LBA_lower:
    dd 0
.LBA_upper:
    dd 0


; ---------------------------------------------------------
; Real_mode_disk_read
;
; Input:
;   AX = starting LBA sector
;   CX = number of sectors
;   BX = destination offset
;   DX = destination segment
;
; Example:
;
;   AX = 1
;   CX = 10
;   BX = 0
;   DX = 0x8000
;
; means:
;
;   read sectors starting at LBA 1
;   read 10 sectors
;   put them at physical address 0x80000
;
; because:
;
;   0x8000 * 16 + 0 = 0x80000
;
; ---------------------------------------------------------

Real_mode_disk_read:

    ; BIOS function 42h supports up to 127 sectors per call.
    cmp cx, 127
    jbe .read_chunk

    ; Save everything because we're going to make
    ; another call with only 127 sectors.
    pusha

    mov cx, 127
    call Real_mode_disk_read

    popa

    ; Advance the starting LBA by 127 sectors.
    add ax, 127

    ; Advance destination by 127 * 512 bytes.
    ;
    ; We advance the SEGMENT rather than BX so that
    ; BX remains zero and we don't run into 16-bit
    ; offset/boundary problems.
    add dx, (127 * 512) / 16

    ; Remaining sectors.
    sub cx, 127

    jmp Real_mode_disk_read


.read_chunk:

    ; Fill in DAP.

    mov [DAP.LBA_lower], eax
    mov [DAP.num_sectors], cx
    mov [DAP.buf_offset], bx
    mov [DAP.buf_segment], dx

    ; BIOS needs the boot drive number in DL.
    mov dl, [disk]

    mov si, DAP
    mov ah, 0x42
    int 0x13

    jc .print_error

    ret


.print_error:
    mov si, disk_error_message
    call Real_mode_println

.halt:
    hlt
    jmp .halt
