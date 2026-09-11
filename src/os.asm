stage1_start:
    times 90 db 0   ; bios parameter block goes here (???)
    %include "src/bootloader/stage1.asm"
stage1_end:

stage2_start:
    %include "src/bootloader/stage2.asm"
    align 512, db 0
stage2_end:

kernel_start:
    %include "src/kernel/kernel.asm"
    align 512, db 0
kernel_end:
