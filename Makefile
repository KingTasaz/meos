.PHONY: all clean .force-rebuild

all: build/os.img


# --- Kernel ---
KERNEL_CFLAGS := -ffreestanding -mno-red-zone -m64 -mcmodel=kernel

KERNEL_C_OBJS := \
	build/kernel_c.o \
	build/keyboard_c.o \
	build/memory_c.o \
	build/scheduler_c.o \
	build/disk_c.o

KERNEL_OBJS := \
	build/kernel.o \
	$(KERNEL_C_OBJS)

build/kernel.o: src/kernel/kernel.asm .force-rebuild
	nasm -f elf64 src/kernel/kernel.asm -o build/kernel.o

build/%_c.o: src/kernel/%.c .force-rebuild
	x86_64-elf-gcc $(KERNEL_CFLAGS) -c $< -o $@

build/kernel.elf: $(KERNEL_OBJS) linker.ld
	x86_64-elf-ld -T linker.ld -o $@ $(KERNEL_OBJS) -g

build/kernel.bin: build/kernel.elf
	x86_64-elf-objcopy -O binary $< $@



# --- Bootloader ---
build/bootloader.bin: src/boot.asm build/kernel.bin .force-rebuild
	@KERNEL_SECTORS=$$(powershell -NoProfile -Command "[math]::Ceiling((Get-Item 'build/kernel.bin').Length / 512)"); \
	echo KERNEL_SECTORS=$$KERNEL_SECTORS; \
	nasm -dKERNEL_SECTORS=$$KERNEL_SECTORS -f bin src/boot.asm -o build/bootloader.bin



# --- Final Image ---
build/os.img: build/bootloader.bin build/kernel.bin
	powershell -NoProfile -Command "[IO.File]::WriteAllBytes('build/os.img', [IO.File]::ReadAllBytes('build/bootloader.bin') + [IO.File]::ReadAllBytes('build/kernel.bin'))"
	qemu-img resize -f raw build/os.img 100M



# -- Clean --
clean:
	del /Q build\*.bin build\*.o build\*.elf build\*.img 2>NUL

.force-rebuild: