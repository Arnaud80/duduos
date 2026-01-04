#!/bin/sh
# This script creates a bootable UEFI USB image containing the UEFI application and kernel.
dd if=/dev/zero of=img/usb.img bs=1k count=1440
mformat -i img/usb.img -f 1440 ::
mmd -i img/usb.img ::/EFI
mmd -i img/usb.img ::/EFI/BOOT
mcopy -i img/usb.img bin/BOOTX64.EFI ::/EFI/BOOT
mcopy -i img/usb.img kernel/bin/kernel.elf ::/

# To boot the UEFI application using QEMU
# qemu-system-x86_64 \
#     -enable-kvm \
#     -cpu host \
#     -drive if=pflash,format=raw,readonly=on,file=/usr/share/ovmf/OVMF.fd \
#     -drive if=none,id=usbdrive,format=raw,file=img/usb.img \
#     -device qemu-xhci,id=xhci \
#     -device usb-storage,bus=xhci.0,drive=usbdrive,removable=on \
#     -machine q35 \
#     -m 2G \
#     -cpu qemu64,+slowdown

# -s -S  # For debugging with gdb
# gdb -ex "target remote :1234" -ex "stepi"

# To create a real usb drive
# Create a GPT partition table with fdisk 
# sudo fdisk /dev/sdX
# choose option to create a new empty GPT partition table
# create a new partition of type EFI System
# write the changes and exit
# Format the partition as FAT32
# sudo mkfs.fat -F32 /dev/sdX1
# Mount the partition and copy the files
# sudo mount /dev/sdX1 /mnt
# sudo mkdir -p /mnt/EFI/BOOT
# sudo cp BOOTX64.EFI /mnt/EFI/BOOT/
# sudo cp kernel.elf /mnt/