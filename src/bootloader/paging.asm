BITS 16

; everything here is copied from https://alamot.github.io/os_stage2/

; Paging flag bits
PAGE_PRESENT    equ (1 << 0)               ; Bit 0 => Page present
PAGE_WRITE      equ (1 << 1)               ; Bit 1 => Page writable
PAGE_LARGE_SIZE equ (1 << 7)               ; Bit 7 => 2MB page size, ignore PT

; Addresses to store the paging structures
PML4         equ 0xB000
PDPT_LOW     equ (PML4 + 0x1000)
PD_LOW       equ (PML4 + 0x2000)
PDPT_HIGH    equ (PML4 + 0x3000)
PD_HIGH      equ (PML4 + 0x4000)

; Kernel virtual address
KERNEL_VIRT_BASE equ 0xFFFFFFFF80000000 ; High-half base (48-bit address)

; Extract indices from KERNEL_VIRT_BASE for page table structure
PML4_INDEX   equ ((KERNEL_VIRT_BASE >> 39) & 0x1FF)  ; Bits 47-39
PDPT_INDEX   equ ((KERNEL_VIRT_BASE >> 30) & 0x1FF)  ; Bits 38-30
PD_INDEX     equ ((KERNEL_VIRT_BASE >> 21) & 0x1FF)  ; Bits 29-21
PT_INDEX     equ ((KERNEL_VIRT_BASE >> 12) & 0x1FF)  ; Bits 20-12

; Segment Selector = (Index * 8) + (TI * 4) + RPL = (1 * 8) + (0 * 4) + 0 = 8   
; RPL (Requestor Privilege Level - Bits 1-0): 0 is highest, 3 is lowest 
; TI (Table Indicator - Bit 2): 0 => GDT, 1 => LDT
; Index (Bits 15-3): The index of the segment descriptor within the GDT.                   
CODE_SEL equ 8
DATA_SEL equ 16


; TSS - for switching between ring 0/3 execution
%define STAGE2_BASE 0x7E00
ALIGN 16
TSS_START:
    dd 0                    ; reserved
    dq 0                    ; RSP0
    dq 0                    ; RSP1
    dq 0                    ; RSP2
    dq 0                    ; reserved
    dq 0, 0, 0, 0, 0, 0, 0  ; IST1-7
    dq 0                    ; reserved
    dw 0                    ; reserved
    dw TSS_END - TSS_START  ; IOPB offset == TSS size => no I/O bitmap present
TSS_END:


TSS_BASE equ (STAGE2_BASE + TSS_START - $$)
TSS_BASE2 equ (STAGE2_BASE + TSS_END - $$)

TSS_LIMIT equ (TSS_BASE2 - TSS_BASE - 1)
TSS_BASE_HIGH equ (KERNEL_VIRT_BASE + TSS_BASE)


; The Global Descriptor Table describes memory segments during code execution
GDT:
  .Null:
    dq 0x0000000000000000  ; Null Descriptor (should be present).
  .Code:
    dq 0x00209A0000000000  ; 64-bit code descriptor (exec/read).    ; offset 8  (0x08)
    dq 0x0000920000000000  ; 64-bit data descriptor (read/write).   ; offset 16 (0x10)
  .uCode:
    dq 0x00AFFA000000FFFF                                           ; 24        (0x18)
    dq 0x00DFF2000000FFFF                                           ; 32        (0x20)
  .TSS:
    dw TSS_LIMIT & 0xFFFF                                           ; 40        (0x28)
    dw TSS_BASE_HIGH & 0xFFFF
    db (TSS_BASE_HIGH >> 16) & 0xFF
    db 10001001b
    db (TSS_LIMIT >> 16) & 0x0F
    db (TSS_BASE_HIGH >> 24) & 0xFF
    dd (TSS_BASE_HIGH >> 32) & 0xFFFFFFFF
    dd 0
  ALIGN 4                  ; Align the pointer field on a 4-byte boundary.
    dw 0                   ; Padding.
  GDTR:
  .Length dw $ - GDT - 1   ; 16-bit Size (Limit) of GDT.
  .Base   dd GDT           ; 32-bit Base Address of GDT 
                           ; (CPU will zero extend to 64-bit)


Prepare_paging:
; ES:EDI is a pointer to a valid 4096b aligned 16kb buffer
; SS:ESP is a pointer to memory that can be used as a small stack

    ; zero out the 20kb buffer
    xor ax, ax
    mov es, ax
    mov edi, PML4
    push di ; (rep stosd modifies di)
    mov ecx, 5*0x1000/4 ; 5120 dwords (20kb)
    xor eax, eax
    cld
    rep stosd
    pop di

    ; low (identity) mapping (??)
    lea eax, [PDPT_LOW]                 ; page directory pointer table
    or eax, PAGE_PRESENT | PAGE_WRITE   ; set flags
    mov [PML4], eax

    lea eax, [PD_LOW]                   ; page directory
    or eax, PAGE_PRESENT | PAGE_WRITE
    mov [PDPT_LOW], eax

    mov eax, 0
    or eax, PAGE_PRESENT | PAGE_WRITE | PAGE_LARGE_SIZE
    mov [PD_LOW], eax

    ; "High-half kernel mapping" (??)
    lea eax, [PDPT_HIGH]
    or eax, PAGE_PRESENT | PAGE_WRITE
    mov [PML4+PML4_INDEX*8], eax

    lea eax, [PD_HIGH]
    or eax, PAGE_PRESENT | PAGE_WRITE
    mov [PDPT_HIGH+PDPT_INDEX*8], eax

    mov di, PD_HIGH
    xor eax, eax
    mov ecx, 512
    .MapLoop:
        or eax, PAGE_PRESENT | PAGE_WRITE | PAGE_LARGE_SIZE
        mov [di], eax
        mov [di + 4], dword 0
        add di, 8
        add eax, 0x200000
        loop .MapLoop

    ret