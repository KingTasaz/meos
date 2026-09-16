ENTRY(_start)
SECTIONS
{
    . = 0x00400000;   /* user code is mapper here */
    .text : { *(.text*) }
    .data : { *(.data*) }
    .rodata : { *(.rodata*) }
    .bss : { *(.bss*) }
}