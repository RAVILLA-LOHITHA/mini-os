#!/bin/bash

echo "Building C-based OS..."

# Compile kernel.c
gcc -m32 -ffreestanding -fno-pic -Os -c kernel.c -o kernel_c.o

# Assemble kernel entry
nasm -f elf32 kernel_simple.asm -o kernel_entry.o

# Link kernel
ld -m elf_i386 -Ttext 0x1000 --oformat binary kernel_entry.o kernel_c.o -o kernel.bin

# Assemble bootloader
nasm -f bin boot_simple.asm -o boot.bin

# Create OS image
cat boot.bin kernel.bin > os-image-c.bin

# Pad to floppy size
dd if=/dev/zero of=floppy-c.img bs=512 count=2880 2>/dev/null
dd if=os-image-c.bin of=floppy-c.img conv=notrunc 2>/dev/null

echo "Build complete! Run with: qemu-system-i386 -fda floppy-c.img"
