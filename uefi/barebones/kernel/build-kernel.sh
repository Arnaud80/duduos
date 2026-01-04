#!/bin/bash

# Pre-requesites:
# Download x86_64-elf-gcc in $HOME/toolchain
# https://newos.org/toolchains/x86_64-elf-7.5.0-Linux-x86_64.tar.xz

# Set up environment for cross-compilation
export PATH="$HOME/toolchain/x86_64-elf-7.5.0-Linux-x86_64/bin:$PATH"

# 1. COMPILE
# -fno-pic: Generate code with absolute addresses (essential for -Ttext 0x100000)
# -mno-*: Disable FPU/SSE usage in the kernel (safe for OS dev)
x86_64-elf-gcc -ffreestanding -fno-pic -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -c kernel.c -o obj/kernel.o

# 2. LINK
# -n: Disable section alignment (Compact binary, easier for simple loaders)
# -Ttext 0x100000: Hardcode the kernel address
x86_64-elf-ld -n -o bin/kernel.elf -Ttext 0x100000 --oformat elf64-x86-64 obj/kernel.o