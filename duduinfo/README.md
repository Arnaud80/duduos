## Pre-requesites:

### Download gnu-efi library files

```bash
mkdir -p gnu-efi/lib
cd gnu-efi/lib
wget https://raw.githubusercontent.com/vathpela/gnu-efi/74bd9b60ba4b59117490ffd54b9fb68bbe91d6b8/inc/lib.h
wget https://raw.githubusercontent.com/vathpela/gnu-efi/refs/heads/master/lib/data.c
```

### Set NULL for missing functions in data.c

```c
EFI_UNICODE_COLLATION_INTERFACE   LibStubUnicodeInterface = {
     NULL, //LibStubStriCmp,
     NULL, //LibStubMetaiMatch,
     NULL, //LibStubStrLwrUpr,
     NULL, //LibStubStrLwrUpr,
     NULL,   // FatToStr
     NULL,   // StrToFat
     NULL    // SupportedLanguages
};
 ```

### Download x86_64-elf-gcc in $HOME/toolchain

```bash
wget https://newos.org/toolchains/x86_64-elf-7.5.0-Linux-x86_64.tar.xz
```

## Tips:

### To boot the UEFI application using QEMU

```bash
qemu-system-x86_64 \
    -enable-kvm \
    -cpu host \
    -drive if=pflash,format=raw,readonly=on,file=/usr/share/ovmf/OVMF.fd \
    -drive if=none,id=usbdrive,format=raw,file=img/usb.img \
    -device qemu-xhci,id=xhci \
    -device usb-storage,bus=xhci.0,drive=usbdrive,removable=on \
    -machine q35 \
    -m 2G \
    -cpu qemu64
```
Add this option debugging with gdb
```bash
-s -S
```

```bash
gdb -ex "target remote :1234" -ex "stepi"
```

### To create a real usb drive

Create a GPT partition table with fdisk on your USB stick.

>⚠️ **Warning:** Replace `sdX` with the actual device name (check with `lsblk` first)!
>
>🚨 **Important** Double-check the device before running `fdisk`!

```bash
sudo fdisk /dev/sdX 
```

- Choose option to create a new empty GPT partition table
- Create a new partition of type EFI System
- write the changes and exit

Format the partition as FAT32

```bash
sudo mkfs.fat -F32 /dev/sdX1
```

Mount the partition and copy the files

```bash
sudo mount /dev/sdX1 /mnt
```

Create the expected path and copy files

```bash
sudo mkdir -p /mnt/EFI/BOOT
sudo cp BOOTX64.EFI /mnt/EFI/BOOT/
sudo cp kernel.elf /mnt/
```
