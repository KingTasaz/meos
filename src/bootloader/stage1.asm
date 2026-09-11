BITS 16     ; 16 bit real mode
ORG 0x7C00  ; bootloader starts here in memory

stage1_entrypoint:
    jmp 0x0000:.setup_segments

    .setup_segments:
    xor ax, ax  ; set registers to 0
    mov ss, ax
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    ; temporary stack below 0:0x7C00
    mov sp, stage1_entrypoint

    cld ; clear direction flag (?)

    ; Load Stage 2
    mov [disk], dl
    mov ax, (stage2_start-stage1_start)/512 ; ax: start sector
    mov cx, (kernel_end-stage2_start)/512   ; cx: number of sectors to read
    mov bx, stage2_start                    ; bx: offset of buffer
    xor dx, dx                              ; dx: segment of buffer
    call Real_mode_disk_read

    ; print Stage 1 Finished
    mov si, stage1_message
    call Real_mode_println

    ; Jump to Stage 2
    jmp stage2_entrypoint


    .halt: hlt
    jmp .halt   ; infinite halt incase of error

; Include
%include "src/bootloader/disk.asm"
%include "src/bootloader/print.asm"


; Padding
times 510-($-$$) db 0
dw 0xAA55   ; last 2 bytes tell BIOS that this is a boot sector


