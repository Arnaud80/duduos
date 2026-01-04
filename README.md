# duduOS
My journey to create duduOS my own OS just for fun and learn ...

Mainly inspired from https://wiki.osdev.org/Expanded_Main_Page, where I learn a lot !

## Step 1 - barbones-x86-32
I started with the barbones-x86-32, where I learn how to create a kernel, launched from Grub.

That was fun, and I learn :
- How to setup a cross compiler
- The magic Grub multiboot number 0x1BADB002
- How to use qemu
- Writed 'used' some asm line of code, since a will ...

Nice ! But that's in 32bits. And I want to know how it's working in 64bits.
Let's try limine-x86-64

## Step 2 - limine-x86-64

Very interesting exercise, but I want to understand the full sequence from the power on of my laptop, so Grub usage is not what I want. Let's create a my own Bootloader.

## Step 3 - babyBL

Very cool, happy to code in ASM, but quickly I undersand than this method in a Legacy one, not compatible with my laptop. UEFI seem the new standard, so let's discover that.

## Step 4 - uefi





