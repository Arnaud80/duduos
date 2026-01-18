#!/bin/sh

# 1. Compile the bootloader source to object
gcc -I/usr/include/efi -I/usr/include/efi/x86_64 -I/usr/include/efi/protocol \
    -fno-stack-protector -fpic -fshort-wchar -mno-red-zone -maccumulate-outgoing-args \
    -DEFI_FUNCTION_WRAPPER \
    -c src/bootloader.c -o obj/bootloader.o

# 2. Link it as an ELF shared object (.so)
ld -shared -Bsymbolic -nostdlib -znocombreloc \
    -T /usr/lib/elf_x86_64_efi.lds \
    -L /usr/lib \
    /usr/lib/crt0-efi-x86_64.o obj/bootloader.o \
    -lgnuefi -lefi \
    -o obj/bootloader.so

# 3. Convert the .so to a proper UEFI .efi executable
objcopy -j .text -j .sdata -j .data -j .dynamic -j .dynsym -j .rel* -j .rela* \
    --target=efi-app-x86_64 obj/bootloader.so bin/BOOTX64.EFI
