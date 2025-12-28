#!/bin/sh

# Download the latest Limine binary release for the 10.x branch.
git clone https://codeberg.org/Limine/Limine.git limine --branch=v10.x-binary --depth=1

# Build "limine" utility.
make -C limine

# Copy the relevant files over.
mkdir -p iso/boot/limine
cp -v bin/duduos iso/boot/
cp -v limine.conf limine/limine-bios.sys limine/limine-bios-cd.bin \
      limine/limine-uefi-cd.bin iso/boot/limine/

# Create the EFI boot tree and copy Limine's EFI executables over.
mkdir -p iso/EFI/BOOT
cp -v limine/BOOTX64.EFI iso/EFI/BOOT/
cp -v limine/BOOTIA32.EFI iso/EFI/BOOT/

# Create the bootable ISO.
xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin \
        -no-emul-boot -boot-load-size 4 -boot-info-table -hfsplus \
        -apm-block-size 2048 --efi-boot boot/limine/limine-uefi-cd.bin \
        -efi-boot-part --efi-boot-image --protective-msdos-label \
        iso -o duduos.iso

# Install Limine stage 1 and 2 for legacy BIOS boot.
./limine/limine bios-install duduos.iso