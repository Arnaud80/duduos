#!/bin/sh

# Download gnu-efi library files
#mkdir -p gnu-efi/lib
#cd gnu-efi/lib
#wget https://raw.githubusercontent.com/vathpela/gnu-efi/74bd9b60ba4b59117490ffd54b9fb68bbe91d6b8/inc/lib.h
#wget https://raw.githubusercontent.com/vathpela/gnu-efi/refs/heads/master/lib/data.c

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

# Compile UEFI application
#x86_64-w64-mingw32-gcc -ffreestanding -I/usr/include/efi -I/usr/include/efi/x86_64 -I/usr/include/efi/protocol -c -o obj/hello.o hello.c
#x86_64-w64-mingw32-gcc -ffreestanding -I/usr/include/efi -I/usr/include/efi/x86_64 -I/usr/include/efi/protocol -c -o obj/data.o gnu-efi/lib/data.c
#x86_64-w64-mingw32-gcc -nostdlib -Wl,-dll -shared -Wl,--subsystem,10 -e efi_main -o bin/BOOTX64.EFI obj/hello.o obj/data.o

# 1. Compile
gcc -I/usr/include/efi -I/usr/include/efi/x86_64 -I/usr/include/efi/protocol \
    -fno-stack-protector -fpic -fshort-wchar -mno-red-zone \
    -maccumulate-outgoing-args -DEFI_FUNCTION_WRAPPER \
    -c hello.c -o obj/hello.o

# 2. Link as .so
ld -shared -Bsymbolic -nostdlib -znocombreloc \
    -T /usr/lib/elf_x86_64_efi.lds \
    /usr/lib/crt0-efi-x86_64.o obj/hello.o \
    -L/usr/lib -lgnuefi -lefi \
    -o obj/hello.so

# 3. Convert to .efi
objcopy -j .text -j .sdata -j .data -j .dynamic -j .dynsym -j .rel* -j .rela* \
    --target=efi-app-x86_64 obj/hello.so bin/BOOTX64.EFI