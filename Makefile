.PHONY: clean, .force-rebuild
all: bootloader.bin

bootloader.bin: src/os.asm .force-rebuild
	nasm -fbin src/os.asm -o build/os.bin

clean:
	rm build/*.bin