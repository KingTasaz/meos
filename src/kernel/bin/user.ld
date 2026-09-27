ENTRY(_start)
SECTIONS
{
    . = 0x00400000;   /* user code is mapped here */
    .text : { *(.text.start) *(.text*) }
    .data : {
        *(.data*)
        *(.bss*)
        *(COMMON)
    }
    .rodata : { *(.rodata*) }
}