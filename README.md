# duduOS

My journey to create duduOS my own OS just for fun and learn ...

Mainly inspired from <https://wiki.osdev.org/Expanded_Main_Page>, where I learn a lot !

## Step 1 - barbones-x86-32

Source code: <https://github.com/Arnaud80/duduos/tree/master/barbones-x86-32>\
Tutorial: <https://wiki.osdev.org/Bare_Bones>

I started with the barbones-x86-32, where I learn how to create a kernel, launched from Grub.

That was fun, and I learned:

- How to setup a cross compiler
- The magic Grub multiboot number 0x1BADB002
- How to use qemu
- Writed some asm line of code, since a will ...

Nice ! But that's in 32bits. And I want to know how it's working in 64bits, let's try limine-x86-64 !

## Step 2 - limine-x86-64

Source code: <https://github.com/Arnaud80/duduos/tree/master/limine-x86-64>\
Tutorial: <https://wiki.osdev.org/Limine_Bare_Bones>

Very interesting exercise, but I want to understand the full sequence from the power on of my laptop, so Grub usage is not what I want. Let's create a my own Bootloader.

## Step 3 - babyBL

Source code: <https://github.com/Arnaud80/duduos/tree/master/babyBL>\
Just followed the Step 1 & 2 of the Baby step tutorial: <https://wiki.osdev.org/Category:Babystep>

It was very cool, and I was happy to code in ASM, but quickly I understood that this method is a legacy one, not compatible with my laptop. UEFI seems to be the new standard and the only way to boot my Dell XPS 17 9700 098F, so let's explore that.

## Step 4 - uefi

Source code: <https://github.com/Arnaud80/duduos/tree/master/uefi>\
Tutorial: <https://wiki.osdev.org/UEFI>

Yes! I created my BootLoader and my Kernel who just display a green square on greyback ground ... But I have the basis to continue further now.

Let's create now my onw glyphs (font) or find an opensource one to be abble to simply write information system on the screen.

## Step 5 - duduinfo (Information system)

Source code: <https://github.com/Arnaud80/duduos/tree/master/duduinfo>\
References:
- <https://wiki.osdev.org/PC_Screen_Font>
- <https://wiki.osdev.org/Scalable_Screen_Font>
- <https://uefi.org/specs/UEFI/2.11/index.html>
- <https://www.dmtf.org/sites/default/files/standards/documents/DSP0134_3.9.0.pdf>

Let's call that duduinfo, my objectives here are :

- Boot the computer with the UEFI Boot Loader
- Write or find a library to use my own Glyphs or use an open source one
- Display the information system of the computer
  - Computer model
  - RAM
  - CPU
  - Graphic adapter
  - Network card
  - ...  
- From here I'll try to more document and structure what I'm doing.
  - One new README.md file in the project folder for the pre-requesist and tools documentation

### Font decisions

PSF (PC Screen Font) or SSFN (Scalable Screen Font)?

I decide to use SSFN who seem more modern and better for scallable font.

To do that

1. Download the GNU Unifont in OTF Format <https://unifoundry.com/unifont/index.html>
2. Convert it in SSFN format with sfnconv <https://gitlab.com/bztsrc/scalable-font2>

    ```bash
    sfnconv -U -B 16 myfont.ttf myfont.sfn
    ```

3. Implementation of the sfn library in the Kernel

### SMBIOS learnings

From the bootloader we are passing to the Kernel the SMBIOS and ACPI memory address.
The EFI System tables contains severable tables identified with a unique GUID.
Each GUID refere to different information, the GUID for SMBIOS are :

- EB9D2D31-2D88-11D3-9A16-0090273FC14D for SMBIOS V2
- F2FD1544-9794-4A2C-992E-E5BBCF20E394 for SMBIOS V3

The SMBIOS buffer contain different data, the TYPE 1 is refering to the System Information containing the Manufacturer information.

### Results

I'm suprise, that my DELL XPS 9700 is using SMBIOS V2, more accuratly the v3.2 of the V2 ^^
I'm adding the screenshots of my QEMU Boot and the pictures of my Laptop in the folder doc/images.
![DELL XPS 9700 Bootloader](./duduinfo/doc/images/DELL%20XPS%209700%20-%20bootloader.jpg)
![DELL XPS 9700 Kernel](./duduinfo/doc/images/DELL%20XPS%209700%20-%20kernel.jpg)
![QEMU BootLoader](./duduinfo/doc/images/QEMU-bootloader.png)
![QEMU Kernel](./duduinfo/doc/images/QEMU-kernel.png)







