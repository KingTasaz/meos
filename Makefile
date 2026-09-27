#
#		 ======================== TODO =========================
#
#	Current Major Goal:		
#							Window Management
#
# [x] - tell memory when pages are used beyond its initial assumptions (e.g. graphics.h)
# [x] - give graphics.c a function to create a new framebuffer (might require alloc_page optimizations)
# [x] - give terminal.c functionality to manage the kernel terminal framebuffer
#        -> keep track of cursor position
#        -> custom putc(), clearline(), newline(), scroll(), and clearscreen() implementations
#        -> character colouring?
#        -> note that all program printfs will go through here too so eventually change that
#           to feed into their 'parent process' if they have one
# [x] - add kill_process to kill programs remotely (realistically just from kernel)
#		  -> this will require changing some paging structures
#		  -> allow passing in which pml4 table you want into the mapping functions
#         -> look into linux direct map / physmap ? need to map all pml4s
# [x] - add trust levels to programs to show their capabilities
#         -> uint64_t bitmap e.g. CAP_DRIVER or CAP_FRAMEBUFFER or CAP_KERNEL
#         -> only the kernel can set a programs capabilities
#         -> functions can check currentProgram->capabilities before doing dangerous operations
# [x] - add share_mem_map to share PHYSICAL pages into programs (e.g. shared framebuffer)
# [x] - create small driver mapping table (program_t* drivers[])
# [x] - add syscall(GET_DRIVER, DRIVER_ID) to get handles to running driver programs
# [x] - Provide user programs with a malloc() function (prob just map directly to kmalloc)
# [x] - add syscall(SEND) and syscall(RECEIVE) for 'mailboxes' on each program
#        -> for sending, i assume each program will have a specific area for 'output' so it just passes size and target
#        -> for receiving, can probably use args page as package array so recv might not even need to be a syscall?
# [x] - give graphics.c a function to create a new framebuffer + switching between current buffer
# [x] - create Feline (the window manager) and give it a framebuffer from graphics.c
#		 -> and switch to that framebuffer
#		 -> programs can send a letter asking for a new window with width, height, and a physical pointer to its buffer
#		 -> wm keeps track of x and y, and draws each window each frame
#        -> note that this doesnt have to be efficient rn (or ever). really doubt more than 10 windows at a time
# [ ] - special terminal keyword to run program asyncornously
#        -> was gonna say this is needed for window testing but i guess it kinda isnt?
#        -> its probably good to see a program's output to test if its contacting wm properly
#        -> either way, also give program_t a flag for whether it it allows putc calls to the terminal
#           -> programs with the flag set will have their outputs directed to the terminal output
#           -> otherwise, check if the program has a parent program and route the output there
#           -> otherwise, discard the call
#
#		 =======================================================
#
#	Optimizations:
#								check all the TODOs
#								gpu acceleration (virtio-gpu)
#								switch disk reading mode
#
#
#	Next Major Goals:	
#								Resource Monitoring
#								 -> ram usage
#								 -> disk usage
# 								 -> possibly CPU usage or per-program usage?
#                                    -> (calculate percentage time share and subtract idle percent)
#
#								Mouse and Keyboard
#								 -> keep track of mouse position
#                                -> get clicks and set active windows/programs
#                                -> window event loops? (for keypresses / winsignals)
#
#								Prettify the Windows!
#								 -> borders, close button
#
#                               Basic Desktop Environment
#                                -> image viewer
#                                -> create icons
#                                -> desktop background
#								 -> task bar
#                                -> start menu? (usr/bin/* ???)
#
#								Time and Date
#								 -> ticks are not very accurate
#								 -> get local time and put it on the task bar
#
#								Determine more file structuring
#                                -> where should installed programs store their data?
#                                   (assets, configs, binaries)
#                                
#                               Terminal Emulator (kitten)
#                                -> pun on kitty t.e.
#                                -> more /bin commands (mkdir, rm? idk)
#
#								File Explorer (caFE)
#                                -> cat File Explorer
#                                -> yes everything will be a cat pun
#
#								Sound
#								Networking
#								Settings and settings app
#								Look into porting programs / cross compiling
#								prettify party two (make pretty like ricing)
#								Possibly look into gpu acceleration
#								Possibly look into multi-cpu (core) threading
#								Text editor
#								Code editor?
#								code compiler??
#								internet browser???
#								kernel hotfixing so i dont have to always reset the filesystem
#								
#	Final Goals:
#								Play a game on the OS (perhaps even written in the OS)
#								Watch a youtube video!!
#								join a discord call?!??!
#


.PHONY: all clean .force-rebuild

all: build/os.img build/bin/meow.bin build/bin/upt.bin build/bin/feline.bin


# --- Kernel ---
KERNEL_CFLAGS := -ffreestanding -mno-red-zone -m64 -mcmodel=kernel -O2 \
						-fno-strict-aliasing -fno-delete-null-pointer-checks -fwrapv \
						-mno-sse -mno-sse2
USER_CFLAGS := -ffreestanding -mno-red-zone -m64 \
						-mno-sse -mno-sse2
# disabling optimization registers until i enable them in bootloader

KERNEL_C_SRCS := $(wildcard src/kernel/*.c)
KERNEL_C_OBJS := $(patsubst src/kernel/%.c,build/%_c.o,$(KERNEL_C_SRCS))

# --- Embedded files (bin/meow, usr/Photos/cat.bmp, etc) ---
# Anything placed in src/kernel/embed_staging/ will be put into the boot image
EMBED_ASSET_SRCS  := $(wildcard src/kernel/embed_staging/*)
EMBED_ASSET_NAMES := $(notdir $(EMBED_ASSET_SRCS))

EMBED_GENERATED_NAMES := meow.bin upt.bin feline.bin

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

# Feline
build/bin/feline.o: src/kernel/bin/feline.c .force-rebuild | build/bin
	x86_64-elf-gcc $(USER_CFLAGS) -c $< -o $@
build/bin/feline.elf: build/bin/feline.o src/kernel/bin/user.ld
	x86_64-elf-ld -T src/kernel/bin/user.ld -o $@ build/bin/feline.o
build/bin/feline.bin: build/bin/feline.elf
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
build/embed_staging/feline.bin: build/bin/feline.bin | build/embed_staging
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