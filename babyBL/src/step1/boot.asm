; Following the Tuto https://wiki.osdev.org/Babystep1
; boot.asm
hang:
    ; infinite loop
    jmp hang

    ; Preprocessor directive (not executable code)
    ; This ensures the output file is precisely 512 bytes long, as required by the BIOS for a boot sector.
    times 510-($-$$) db 0 

    ; Put the magic numbers in the last two bytes of the 512-byte sector
    ; The 2 lines bellow could be used instead of dw
    ; db 0x55
    ; db 0xAA
    dw 0xAA55 
    

    