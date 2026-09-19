BITS 16

Is_longmode_supported:
; returns eax = 0 if not supported
    mov eax, 0x80000000     ; check for extended processor info
    cpuid
    cmp eax, 0x80000001
    jb .not_supported

    mov eax, 0x80000001     ; check for long mode
    cpuid
    test edx, (1 << 29)
    jz .not_supported

    ret

    .not_supported:
    xor eax, eax
    ret


Enter_long_mode:

    mov edi, PML4
    mov eax, 10100000b  ; PAE and PGE bits
    mov eax, 1 << 5     ; just PAE for now
    mov cr4, eax
    mov edx, edi
    mov cr3, edx        ; edi and cr3 point to PML4
    mov ecx, 0xC0000080 ; read from EFER MSR
    rdmsr
    or eax, 0x00000100  ; LME bit
    wrmsr
    mov eax, cr0        ; activate long mode by
    or eax, 0x80000001  ; enabling paging and protection simultaneously
    mov cr0, eax    
    
    lgdt [rel GDTR]
    jmp CODE_SEL:LONGMODE   ; mode switch jump
LONGMODE:
    BITS 64
    
    mov ax, DATA_SEL    ; set all segments registers to DATA_SEL
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov rax, KERNEL_VIRT_BASE + HIGH_KERNEL
    jmp rax     ; jump to high address mapped kernel
HIGH_KERNEL:
    lea rax, [rel GDT]          ; load high address gdt
    mov [rel GDTR.Base], rax
    lgdt [rel GDTR]
    add rsp, KERNEL_VIRT_BASE   ; set rsp to high address
    mov qword [abs KERNEL_VIRT_BASE + PML4], 0

    mov ax, 0x28 | 0
    ltr ax                      ; load TSS segment of gdt?

    mov rax, cr3        ; flush TLB
    mov cr3, rax

    

    mov rdi, MEMORY_MAP + KERNEL_VIRT_BASE
    movzx rsi, word [memory_map_count + KERNEL_VIRT_BASE]
    mov rdx, KERNEL_SECTORS
    mov rax, KERNEL_ENTRY
    lea r8, [rel graphics_data]   ; graphics pointer
    jmp rax