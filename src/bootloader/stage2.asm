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

memget_error_message dw 20
db 'Failed to map memory'

memget_status_message dw 23
db 'Loading memory mappings'

wnablea20r_message dw 17
db 'enabling A20 line'

setpagetable_message dw 17
db 'Mapping Pagetable'

pic_message dw 15
db 'Configuring PIC'

KERNEL_START_SECTOR equ (stage2_end-stage1_start)/512
KERNEL_LOAD_ADDR equ 0x10000
KERNEL_ENTRY equ 0xFFFFFFFF80010000

MEMORY_MAP equ 0x7000
memory_map_count dw 0

stage2_entrypoint:
    cli

    xor ax, ax
    mov ss, ax
    mov sp, 0x7C00

    mov si, stage2_message
    call Real_mode_println

    mov si, disk_test_message
    call Real_mode_println

    mov si, disk_kern_message
    call Real_mode_println

    ; load kernel
    xor eax, eax
    ;mov [disk], dl
    mov ax, KERNEL_START_SECTOR
    ;mov ax, 4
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

    mov si, memget_status_message
    call Real_mode_println
    call get_memory_map

    mov si, wnablea20r_message
    call Real_mode_println
    call Enable_A20

    mov si, setpagetable_message
    call Real_mode_println
    call Prepare_paging

    mov si, pic_message
    call Real_mode_println
    call Remap_PIC

    call Setup_graphics

    mov al, byte [vbe_ok]
    add al, 65
    call debug_putc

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


; Memory Map (im too lazy to make a fifth file)
get_memory_map:
    xor ebx, ebx
    xor bp, bp
    xor ax, ax
    mov es, ax
    mov di, MEMORY_MAP

.next_entry:
    mov eax, 0xE820
    mov edx, 0x534D4150 ; "SMAP"
    mov ecx, 24
    int 0x15

    jc .done

    cmp eax, 0x534D4150
    jne .error

    inc bp
    add di, 24

    cmp ebx, 0
    jne .next_entry

.done:
    mov [memory_map_count], bp
    ret

.error:
    mov si, memget_error_message
    call Real_mode_println
    cli
    hlt




; MARK: Graphics
VBE_INFO_BUFFER equ 0x0500
VBE_MODE_BUFFER equ 0x0700

gfx_candidates:
    dw 1280, 720    ;; small window to make launching easier
    dw 1920, 1080
    dw 1280, 720
    dw 1024, 768
    dw 800,  600
    dw 0,    0

mode_list_off dw 0
mode_list_seg dw 0
want_width    dw 0
want_height   dw 0

; results, picked up by the kernel later
graphics_data:
    vbe_fb_phys   dd 0
    vbe_fb_pitch  dd 0
    vbe_width     dw 0
    vbe_height    dw 0
    vbe_bpp       db 0
    vbe_ok        db 0

Setup_graphics:
    xor ax, ax
    mov es, ax
    mov di, VBE_INFO_BUFFER

    mov byte [es:VBE_INFO_BUFFER+0], 'V'
    mov byte [es:VBE_INFO_BUFFER+1], 'B'
    mov byte [es:VBE_INFO_BUFFER+2], 'E'
    mov byte [es:VBE_INFO_BUFFER+3], '2'

    mov ax, 0x4F00
    int 0x10        ; get info
    cmp ax, 0x004F
    jne .fail

    mov ax, [es:VBE_INFO_BUFFER+0x0E]
    mov [mode_list_off], ax
    mov ax, [es:VBE_INFO_BUFFER+0x10]
    mov [mode_list_seg], ax

    mov si, gfx_candidates
.try_candidate:
    mov ax, [si]
    mov [want_width], ax
    mov ax, [si+2]
    mov [want_height], ax
    add si, 4

    mov ax, [want_width]
    or  ax, [want_height]
    jz  .fail

    call find_and_set_mode
    test al, al
    jnz  .success

    jmp .try_candidate

.success:
    mov byte [vbe_ok], 1
    ret

.fail:
    mov byte [vbe_ok], 0
    ret


find_and_set_mode:
    push bx
    push cx
    push dx
    push si
    push di
    push es

    mov si, [mode_list_off]
    mov ax, [mode_list_seg]
    mov es, ax

.next_mode:
    mov cx, [es:si]
    add si, 2
    cmp cx, 0xFFFF
    je .notfound            ; end of list

    push es
    push si
    push cx

    xor ax, ax
    mov es, ax
    mov di, VBE_MODE_BUFFER
    mov ax, 0x4F01          ; cx already holds the mode number
    int 0x10

    pop cx
    pop si
    pop es

    cmp ax, 0x004F
    jne .next_mode

    ; ModeAttributes: bit 0 = supported, bit 7 = LFB available (VBE2+)
    mov ax, [VBE_MODE_BUFFER+0x00]
    test ax, 0x0001
    jz .next_mode
    test ax, 0x0080
    jz .next_mode

    mov ax, [VBE_MODE_BUFFER+0x12]     ; XResolution
    cmp ax, [want_width]
    jne .next_mode

    mov ax, [VBE_MODE_BUFFER+0x14]     ; YResolution
    cmp ax, [want_height]
    jne .next_mode

    mov al, [VBE_MODE_BUFFER+0x19]     ; BitsPerPixel
    cmp al, 32
    jne .next_mode

    ; match found
    mov bx, cx
    or  bx, 0x4000
    mov ax, 0x4F02
    int 0x10
    cmp ax, 0x004F
    jne .next_mode          ; set fail

    ; success
    xor ax, ax
    mov es, ax

    movzx eax, word [VBE_MODE_BUFFER+0x10]
    mov [vbe_fb_pitch], eax
    mov ax, [VBE_MODE_BUFFER+0x12]
    mov [vbe_width], ax
    mov ax, [VBE_MODE_BUFFER+0x14]
    mov [vbe_height], ax
    mov al, [VBE_MODE_BUFFER+0x19]
    mov [vbe_bpp], al
    mov eax, [VBE_MODE_BUFFER+0x28]
    mov [vbe_fb_phys], eax

    pop es
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    mov al, 1
    ret

.notfound:
    pop es
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    xor al, al
    ret


%include "src/bootloader/a20.asm"
%include "src/bootloader/paging.asm"
%include "src/bootloader/interrupts.asm"
%include "src/bootloader/longmode.asm"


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
