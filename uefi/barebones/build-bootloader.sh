#!/bin/sh

# Pre-requesites:
# Download gnu-efi library files
#mkdir -p gnu-efi/lib
#cd gnu-efi/lib
#wget https://raw.githubusercontent.com/vathpela/gnu-efi/74bd9b60ba4b59117490ffd54b9fb68bbe91d6b8/inc/lib.h
#wget https://raw.githubusercontent.com/vathpela/gnu-efi/refs/heads/master/lib/data.c
#
# Set NULL for missing functions in data.c
# EFI_UNICODE_COLLATION_INTERFACE   LibStubUnicodeInterface = {
#     NULL, //LibStubStriCmp,
#     NULL, //LibStubMetaiMatch,
#     NULL, //LibStubStrLwrUpr,
#     NULL, //LibStubStrLwrUpr,
#     NULL,   // FatToStr
#     NULL,   // StrToFat
#     NULL    // SupportedLanguages
# };

# 1. Compile the bootloader source to object
gcc -I/usr/include/efi -I/usr/include/efi/x86_64 -I/usr/include/efi/protocol \
    -fno-stack-protector -fpic -fshort-wchar -mno-red-zone -maccumulate-outgoing-args \
    -DEFI_FUNCTION_WRAPPER \
    -c bootloader.c -o obj/bootloader.o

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
