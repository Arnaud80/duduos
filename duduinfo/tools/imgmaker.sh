#!/bin/sh
# This script creates a bootable UEFI USB image containing the UEFI application and kernel.
dd if=/dev/zero of=img/usb.img bs=1k count=1440
mformat -i img/usb.img -f 1440 ::
mmd -i img/usb.img ::/EFI
mmd -i img/usb.img ::/EFI/BOOT
mcopy -i img/usb.img ../bootloader/bin/BOOTX64.EFI ::/EFI/BOOT
mcopy -i img/usb.img ../kernel/bin/kernel.elf ::/