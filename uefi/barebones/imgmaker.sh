#!/bin/sh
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