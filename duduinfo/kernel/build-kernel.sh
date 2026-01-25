#!/bin/bash

# Set up environment for cross-compilation
export PATH="$HOME/toolchain/x86_64-elf-7.5.0-Linux-x86_64/bin:$PATH"

# 1. COMPILE
# -fno-pic: Generate code with absolute addresses (essential for -Ttext 0x100000)
# -mno-*: Disable FPU/SSE usage in the kernel (safe for OS dev)
echo "Compiling C sources..."
x86_64-elf-gcc -I/usr/include/efi -ffreestanding -fno-pic -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -I lib -c src/kernel.c -o obj/kernel.o

# 2. CONVERT FONT (New Step)
# This converts the raw .sfn file into a linkable .o object file.
# -I binary: Input format is raw binary
# -O elf64-x86-64: Output format must match your kernel architecture
# -B i386: Sets the architecture metadata (generic x86)
echo "Converting font..."
x86_64-elf-objcopy -I binary -O elf64-x86-64 -B i386 font/unifont-17.0.03.sfn obj/font.o

# 3. LINK
# -n: Disable section alignment (Compact binary, easier for simple loaders)
# -Ttext 0x100000: Hardcode the kernel address
echo "Linking..."
x86_64-elf-ld -n -o bin/kernel.elf -Ttext 0x100000 --oformat elf64-x86-64 obj/kernel.o obj/font.o

echo "Build complete."