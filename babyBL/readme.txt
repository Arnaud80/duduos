Use the build.sh scripts to build the boot.bin in bin folder

To write the bootloader to a USB drive, use the command line bellow and replace /dev/sdax with your USB drive path.
dd if=boot.bin of=/dev/sdax

To test the bootloader in QEMU, uncomment the command line below.
qemu-system-i386 -hda bin/boot.bin
