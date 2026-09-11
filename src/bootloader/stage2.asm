BITS 16

; MARK: Stage 2
; data
stage2_message dw 19
db 'Entering Stage 2...'
longmode_supported_message dw 23
db 'Long mode is supported.'
longmode_not_supported_message dw 27
db 'Long mode is not supported.'
disk_test_message dw 17
db 'Testing disk read'
disk_kern_message dw 14
db 'Loading Kernel'
disk_jump_message dw 20
db 'Jumping to Kernel...'

KERNEL_START_SECTOR equ (stage2_end-stage1_start)/512
KERNEL_LOAD_ADDR equ 0x90000
KERNEL_ENTRY equ 0xFFFFFFFF80090000

stage2_entrypoint:
    mov si, stage2_message
    call Real_mode_println

    mov si, disk_test_message
    call Real_mode_println

    mov si, disk_kern_message
    call Real_mode_println

    ; load kernel
    xor eax, eax
    ;mov [disk], dl
    ;mov ax, (stage2_end-stage1_start)/512 ; ax: start sector
    mov ax, 4
    mov cx, KERNEL_SECTORS & 0xFFFF   ; cx: number of sectors to read
    mov bx, 0                    ; bx: offset of buffer
    mov dx, KERNEL_LOAD_ADDR / 16                            ; dx: segment of buffer
    call Real_mode_disk_read

    ; check if long mode is supported
    call Is_longmode_supported
    test eax, eax
    jz .long_mode_not_supported

    ; supported
    mov si, longmode_supported_message
    call Real_mode_println

    call Enable_A20
    call Prepare_paging
    call Remap_PIC

    mov si, disk_jump_message
    call Real_mode_println
    call Enter_long_mode

    .long_mode_not_supported:
    mov si, longmode_not_supported_message
    call Real_mode_println

    .halt: hlt
    jmp .halt


DELAY:
    push ecx

    mov ecx, 0x5FFFFFFF
    .delay_loop:
        sub ecx, 1
        jnz .delay_loop

    pop ecx
    ret


%include "src/bootloader/a20.asm"
%include "src/bootloader/paging.asm"
%include "src/bootloader/interrupts.asm"
%include "src/bootloader/longmode.asm"