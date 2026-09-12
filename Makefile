.PHONY: all clean .force-rebuild

all: build/os.img


# --- Kernel ---
build/kernel.o: src/kernel/kernel.asm .force-rebuild
	nasm -f elf64 src/kernel/kernel.asm -o build/kernel.o

build/kernel_c.o: src/kernel/kernel.c .force-rebuild
	x86_64-elf-gcc -ffreestanding -mno-red-zone -m64 -c -mcmodel=kernel src/kernel/kernel.c -o build/kernel_c.o

build/keyboard_c.o: src/kernel/keyboard.c .force-rebuild
	x86_64-elf-gcc -ffreestanding -mno-red-zone -m64 -c -mcmodel=kernel src/kernel/keyboard.c -o build/keyboard_c.o

build/timer_c.o: src/kernel/timer.c .force-rebuild
	x86_64-elf-gcc -ffreestanding -mno-red-zone -m64 -c -mcmodel=kernel src/kernel/timer.c -o build/timer_c.o

build/kernel.elf: build/kernel.o build/kernel_c.o build/keyboard_c.o build/timer_c.o linker.ld
	x86_64-elf-ld -T linker.ld -o build/kernel.elf build/kernel.o build/kernel_c.o build/keyboard_c.o build/timer_c.o

build/kernel.bin: build/kernel.elf
	x86_64-elf-objcopy -O binary build/kernel.elf build/kernel.bin



# --- Bootloader ---
build/bootloader.bin: src/boot.asm build/kernel.bin .force-rebuild
	@KERNEL_SECTORS=$$(powershell -NoProfile -Command "[math]::Ceiling((Get-Item 'build/kernel.bin').Length / 512)"); \
	echo KERNEL_SECTORS=$$KERNEL_SECTORS; \
	nasm -dKERNEL_SECTORS=$$KERNEL_SECTORS -f bin src/boot.asm -o build/bootloader.bin



# --- Final Image ---
build/os.img: build/bootloader.bin build/kernel.bin
	powershell -NoProfile -Command "[IO.File]::WriteAllBytes('build/os.img', [IO.File]::ReadAllBytes('build/bootloader.bin') + [IO.File]::ReadAllBytes('build/kernel.bin'))"



# -- Clean --
clean:
	del /Q build\*.bin build\*.o build\*.elf build\*.img 2>NUL

.force-rebuild: