.PHONY: all clean .force-rebuild

all: build/os.img build/bin/meow.bin build/bin/upt.bin


# --- Kernel ---
KERNEL_CFLAGS := -ffreestanding -mno-red-zone -m64 -mcmodel=kernel \
						-fno-strict-aliasing -fno-delete-null-pointer-checks -fwrapv
USER_CFLAGS := -ffreestanding -mno-red-zone -m64

KERNEL_C_SRCS := $(wildcard src/kernel/*.c)
KERNEL_C_OBJS := $(patsubst src/kernel/%.c,build/%_c.o,$(KERNEL_C_SRCS))

# --- Embedded files (bin/meow, usr/Photos/cat.bmp, etc) ---
# Anything placed in src/kernel/embed_staging/ will be put into the boot image
EMBED_ASSET_SRCS  := $(wildcard src/kernel/embed_staging/*)
EMBED_ASSET_NAMES := $(notdir $(EMBED_ASSET_SRCS))

EMBED_GENERATED_NAMES := meow.bin upt.bin

EMBED_NAMES := $(EMBED_ASSET_NAMES) $(EMBED_GENERATED_NAMES)
EMBED_OBJS  := $(patsubst %,build/embed/%.o,$(EMBED_NAMES))

KERNEL_OBJS := \
	build/kernel.o \
	$(KERNEL_C_OBJS) \
	$(EMBED_OBJS)


# --- Kernel Build ---
# Kernel Assembly
build/kernel.o: src/kernel/kernel.asm .force-rebuild
	nasm -f elf64 src/kernel/kernel.asm -o build/kernel.o

# Kernel C
build/%_c.o: src/kernel/%.c .force-rebuild
	x86_64-elf-gcc $(KERNEL_CFLAGS) -c $< -o $@

# Kernel ELF
build/kernel.elf: $(KERNEL_OBJS) linker.ld
	x86_64-elf-ld -T linker.ld -o $@ $(KERNEL_OBJS) -g

# Kernel Binary
build/kernel.bin: build/kernel.elf
	x86_64-elf-objcopy -O binary $< $@


# --- Embed Compilation ---

# Meow
build/bin/meow.o: src/kernel/bin/meow.c .force-rebuild | build/bin
	x86_64-elf-gcc $(USER_CFLAGS) -c $< -o $@
build/bin/meow.elf: build/bin/meow.o src/kernel/bin/user.ld
	x86_64-elf-ld -T src/kernel/bin/user.ld -o $@ build/bin/meow.o
build/bin/meow.bin: build/bin/meow.elf
	x86_64-elf-objcopy -O binary $< $@


# UPT
build/bin/upt.o: src/kernel/bin/upt.c .force-rebuild | build/bin
	x86_64-elf-gcc $(USER_CFLAGS) -c $< -o $@
build/bin/upt.elf: build/bin/upt.o src/kernel/bin/user.ld
	x86_64-elf-ld -T src/kernel/bin/user.ld -o $@ build/bin/upt.o
build/bin/upt.bin: build/bin/upt.elf
	x86_64-elf-objcopy -O binary $< $@


# --- Embed staging ---

build/bin build/embed build/embed_staging:
	mkdir -p $@

# Static assets: copy straight from src/kernel/embed_staging/
build/embed_staging/%: src/kernel/embed_staging/% | build/embed_staging
	cp $< $@

# Generated binaries: copy the build output into embed_staging
build/embed_staging/meow.bin: build/bin/meow.bin | build/embed_staging
	cp $< $@
build/embed_staging/upt.bin: build/bin/upt.bin | build/embed_staging
	cp $< $@

# generate linkable symbols for each embedded file
# _binary_<name>_start / _binary_<name>_end / _binary_<name>_size
build/embed/%.o: build/embed_staging/% | build/embed
	cd build/embed_staging && x86_64-elf-ld -r -b binary -o ../embed/$*.o $*



# --- Bootloader ---
build/bootloader.bin: src/boot.asm build/kernel.bin .force-rebuild
	@KERNEL_SECTORS=$$(powershell -NoProfile -Command "[math]::Ceiling((Get-Item 'build/kernel.bin').Length / 512)"); \
	echo KERNEL_SECTORS=$$KERNEL_SECTORS; \
	nasm -dKERNEL_SECTORS=$$KERNEL_SECTORS -f bin src/boot.asm -o build/bootloader.bin



# --- Final Image ---
build/os.img: build/bootloader.bin build/kernel.bin
	powershell -NoProfile -Command "[IO.File]::WriteAllBytes('build/os.img', [IO.File]::ReadAllBytes('build/bootloader.bin') + [IO.File]::ReadAllBytes('build/kernel.bin'))"
	qemu-img resize -f raw build/os.img 8M