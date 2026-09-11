BITS 16

a20_enabled_message dw 15
db 'A20 is enabled.'
a20_disabled_message dw 16
db 'A20 is disabled.' 
a20_trying_bios dw 34
db 'Trying to enable A20 using BIOS...'
a20_trying_keyb dw 49
db 'Trying to enable A20 using Keyboard Controller...'
a20_trying_io92 dw 40
db 'Trying to enable A20 using IO port 92...'

Enable_A20:
    call Check_A20
    test ax, ax
    jnz .end

    ; try to enable from bios
    mov si, a20_trying_bios
    call Real_mode_println
    call Enable_A20_using_BIOS

    call Check_A20
    test ax, ax
    jnz .end
    
    ; try to enable from keyboard controller
    mov si, a20_trying_keyb
    call Real_mode_println
    call Enable_A20_using_Keyboard_Controller

    call Check_A20
    test ax, ax
    jnz .end

    ; try to enable from IO port 92h
    mov si, a20_trying_io92
    call Real_mode_println
    call Enable_A20_using_IO_port_92

    call Check_A20
    test ax, ax
    jnz .end

    .halt: hlt
    jmp .halt

    .end:
    ret


Check_A20:
    call Real_mode_check_A20
    test ax, ax
    jnz .a20_enabled
        mov si, a20_disabled_message
        call Real_mode_println
        ret
    .a20_enabled:
        mov si, a20_enabled_message
        call Real_mode_println
        ret


Real_mode_check_A20:
    pushf
    push ds
    push es
    push di
    push si
    push dx
    cli ;    clear interrupts

    xor ax, ax
    mov es, ax
    not ax
    mov ds, ax
    mov di, 0x0500  ; these memory addresses are guaranteed to be free to use
    mov si, 0x0510

    ; save original values at those addresses
    mov dl, byte [es:di]
    push dx
    mov dl, byte [ds:si]
    push dx

    mov byte [es:di], 0x00  ; 0:0500
    mov byte [ds:si], 0xFF  ; FFFF:0510
    cmp byte [es:di], 0xFF
    ; ^ if A20 line is disabled, the write to ds:si will actually occur on es:di

    mov ax, 0   ; if cmp returns 0 if equal
    je .a20_disabled
    mov ax, 1

    .a20_disabled:
    pop dx
    mov byte [ds:si], dl
    pop dx
    mov byte [es:di], dl

    pop dx
    pop si
    pop di
    pop es
    pop ds
    popf
    sti; enable interrupts

    ret


Enable_A20_using_BIOS:
    mov ax, 2403h   ; query gate a20 support
    int 15h
    jb .failure     ; int 15h not supported
    cmp ah, 0
    jnz .failure    ; int 15h not supported

    mov ax, 2402h   ; get a20 status
    int 15h
    jb .failure     ; couldnt get status
    cmp ah, 0
    jnz .failure    ; couldnt get status
    cmp al, 1
    jz .success     ; a20 already active

    mov ax, 2401h   ; enable a20
    int 15h
    jb .failure     ; couldnt enable
    cmp ah, 0
    jnz .failure    ; couldnt enable

    .success:
        mov ax, 1
        ret
    .failure:
        mov ax, 0
        ret


Disable_A20_using_BIOS:
    mov ax, 2400h
    int 15h
    ret


Enable_A20_using_Keyboard_Controller:
    cli           ; Clear interrupts.
    call a20wait
    mov al, 0xAD  ; Disable keyboard.
    out 0x64, al
    call a20wait
    mov al, 0xD0  ; Read from input.
    out 0x64, al
    call a20wait2 
    in al,0x60
    push eax
    call a20wait
    mov al, 0xD1  ; Write to output.
    out 0x64, al
    call a20wait
    pop eax
    or al, 2
    out 0x60, al
    call a20wait
    mov al, 0xAE  ; Enable keyboard.
    out 0x64, al
    call a20wait
    sti           ; Enables interrupts.
    ret

a20wait:
    in      al, 0x64
    test    al, 2
    jnz     a20wait
    ret

a20wait2:
    in      al, 0x64
    test    al, 1
    jz      a20wait2
    ret


Enable_A20_using_IO_port_92:
    in al, 0x92  ; Read from port 0x92
    test al, 2   ; Check if bit 1 is set.
    jnz .end     
    or al, 2     ; Activate bit 1.
    and al, 0xFE ; Make sure bit 0 is 0 (it causes a fast reset).
    out 0x92, al
   .end:
    ret