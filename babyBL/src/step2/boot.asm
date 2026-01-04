; Following the Tuto https://wiki.osdev.org/Babystep2
; boot.asm
   ; The code in the boot sector of the disk is loaded by the BIOS at physical address 0000:7c00
   ; which can be addressed as segment:offset 07C0:0000 (since 0x07C0 × 16 = 0x7C00).
   mov ax, 0x07c0
   ; Sets the data segment (DS) register to 0x07C0.
   mov ds, ax 

   ; Loads the offset address of the label msg (the string) into the SI register.
   mov si, msg 

   ; Ensures the direction flag (DF) is 0, so string instructions like lodsb increment SI (move forward through the string) instead of decrementing it.
   cld

; Label marking the start of the printing loop.
ch_loop:
   ; lodsb = LOaDString Byte. Loads the byte at memory address DS:SI into AL.
   ; Automatically increments si by 1 to point to the next byte.
   lodsb
   ; Performs a logical OR of AL with itself. This sets the zero flag (ZF) if AL == 0, without changing AL's value.
   ; zero=end of the string
   or al, al

   ; If ZF is set (So if AL == 0), we've reached the end of the string, so jump to the hang infinite loop.
   jz hang

   ; Call the function 0x0E (Display character) of the interupt 0x10 (Video service)
   mov ah, 0x0E
   mov bh, 0 ; Selects video page 0 (usually the active text page).
   int 0x10

   jmp ch_loop

hang:
   jmp hang

msg   db 'Hello World', 13, 10, 0
   times 510-($-$$) db 0
   dw 0xAA55
    