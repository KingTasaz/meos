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
VBE_MODE_BUFFER equ 0x0500      ; 256-byte scratch buffer, low memory
VBE_MODE_NUM    equ 0x4118      ; 1024x768, 32bpp; bit 14 (0x4000) requests a Linear Framebuffer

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
    mov di, VBE_MODE_BUFFER

    ; Get Mode Info
    mov cx, VBE_MODE_NUM
    mov ax, 0x4F01
    int 0x10
    cmp ax, 0x004F
    jne .fail

    ; Set VBE Mode
    mov bx, VBE_MODE_NUM
    mov ax, 0x4F02
    int 0x10
    cmp ax, 0x004F
    jne .fail

    xor ax, ax
    mov es, ax

    ; Pull the fields the kernel will need out of the returned ModeInfoBlock
    movzx eax, word [es:VBE_MODE_BUFFER + 0x10]   ; BytesPerScanLine
    mov [vbe_fb_pitch], eax
    mov ax,  [es:VBE_MODE_BUFFER + 0x12]          ; XResolution
    mov [vbe_width], ax
    mov ax,  [es:VBE_MODE_BUFFER + 0x14]          ; YResolution
    mov [vbe_height], ax
    mov al,  [es:VBE_MODE_BUFFER + 0x19]          ; BitsPerPixel
    mov [vbe_bpp], al
    mov eax, [es:VBE_MODE_BUFFER + 0x28]          ; framebuffer physical address
    mov [vbe_fb_phys], eax

    mov byte [vbe_ok], 1
    ret

.fail:
    mov byte [vbe_ok], 0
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
