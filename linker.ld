SECTIONS
{
    . = 0xFFFFFFFF80090000;

    .text : AT(0x00090000)
    {
        KEEP(*(.text.entry))
        *(.text*)
    }

    .rodata : AT(0x00090000 + (ADDR(.rodata) - 0xFFFFFFFF80090000))
    {
        *(.rodata*)
    }

    .data : AT(0x00090000 + (ADDR(.data) - 0xFFFFFFFF80090000))
    {
        *(.data*)
    }

    .bss : AT(0x00090000 + (ADDR(.bss) - 0xFFFFFFFF80000000))
    {
        bss_start = .;
        *(.bss*)
        *(COMMON)
        bss_end = .;
    }
}