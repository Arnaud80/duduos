#!/bin/sh

# Set up environment for cross-compilation
export PATH="$HOME/opt/cross/bin:$PATH"

# Define directories
SRC="./src"
BIN="./bin"
OBJ="./obj"
ISO="./iso" # Directory to construct the ISO filesystem

# Compile the bootloader
i686-elf-as ${SRC}/boot.s -o ${OBJ}/boot.o
# Compile the kernel
i686-elf-gcc -c ${SRC}/kernel.c -o ${OBJ}/kernel.o -std=gnu99 -ffreestanding -O2 -Wall -Wextra
# Link the kernel and bootloader
i686-elf-gcc -T linker.ld -o ${BIN}/duduos.bin -ffreestanding -O2 -nostdlib ${OBJ}/boot.o ${OBJ}/kernel.o -lgcc

# Verify multiboot compliance and create ISO
if grub-file --is-x86-multiboot ${BIN}/duduos.bin; then
  echo multiboot confirmed

  mkdir -p ${ISO}/boot/grub
  cp ${BIN}/duduos.bin ${ISO}/boot/duduos.bin
  cp ${SRC}/grub.cfg ${ISO}/boot/grub/grub.cfg
  grub-mkrescue -o ./duduos-image.iso ${ISO} 
else
  echo the file is not multiboot
fi

# To run the OS in QEMU, use the line below:
# qemu-system-x86_64 -boot d -cdrom duduos-image.iso -m 512