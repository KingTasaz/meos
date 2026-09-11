BITS 16

; MARK: Stage 2
; data
stage2_message dw 19
db 'Entering Stage 2...'
longmode_supported_message dw 23
db 'Long mode is supported.'
longmode_not_supported_message dw 27
db 'Long mode is not supported.'

stage2_entrypoint:
    mov si, stage2_message
    call Real_mode_println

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
    call Enter_long_mode

    .long_mode_not_supported:
    mov si, longmode_not_supported_message
    call Real_mode_println

    .halt: hlt
    jmp .halt

%include "src/bootloader/a20.asm"
%include "src/bootloader/paging.asm"
%include "src/bootloader/interrupts.asm"
%include "src/bootloader/longmode.asm"