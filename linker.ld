KERNEL_VMA_BASE = 0xFFFFFFFF80010000;
KERNEL_LMA_BASE = 0x00010000;

SECTIONS
{
    . = KERNEL_VMA_BASE;

    .text : AT(KERNEL_LMA_BASE)
    {
        KEEP(*(.text.entry))
        *(.text*)
    }

    .rodata : AT(KERNEL_LMA_BASE + (ADDR(.rodata) - KERNEL_VMA_BASE))
    {
        *(.rodata*)
    }

    .data : AT(KERNEL_LMA_BASE + (ADDR(.data) - KERNEL_VMA_BASE))
    {
        *(.data*)
    }

    .bss : AT(KERNEL_LMA_BASE + (ADDR(.bss) - KERNEL_VMA_BASE))
    {
        bss_start = .;
        *(.bss*)
        *(COMMON)
        bss_end = .;
    }
}