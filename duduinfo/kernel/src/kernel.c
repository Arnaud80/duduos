#include <stdint.h>
#include <stddef.h>

/* CONFIGURATION: define this BEFORE including the file */
#define SSFN_CONSOLEBITMAP_TRUECOLOR   /* Use 32-bit color (if your VESA/GOP is 32-bit) */

/* IMPLEMENTATION: This enables the code compilation */
#include <ssfn.h>

extern char _binary_font_unifont_17_0_03_sfn_start[];

typedef struct {
    void* BaseAddress;
    uint64_t BufferSize;
    uint32_t Width;
    uint32_t Height;
    uint32_t PixelsPerScanLine;
} Framebuffer;

void _start(Framebuffer* fb) {
    // 1. Disable interrupts immediately
    // We have no IDT (Interrupt Descriptor Table) yet, so any interrupt would crash the CPU.
    asm volatile ("cli");

    // 2. Safety check
    if (fb == 0 || fb->BaseAddress == 0) {
        while (1) asm volatile ("hlt");
    }

    // Pointer to the font data (Variable defined from the linked font object)
    ssfn_src = (ssfn_font_t*)_binary_font_unifont_17_0_03_sfn_start;

    // Setup the destination (your framebuffer)
    ssfn_dst.ptr = fb->BaseAddress;         // Your framebuffer address (e.g., from Multiboot)
    ssfn_dst.w = fb->Width;                 // Screen width
    ssfn_dst.h = fb->Height;                // Screen height
    ssfn_dst.p = fb->PixelsPerScanLine * 4; // Pitch (bytes per line) * 4 for 32-bit color
    ssfn_dst.x = 0;                         // Cursor X position
    ssfn_dst.y = 0;                         // Cursor Y position
    ssfn_dst.fg = 0xFFFFFFFF;               // Foreground color (White)

    /* USAGE: Draw a character */
    ssfn_putc('H');
    ssfn_putc('e');
    ssfn_putc('l');
    ssfn_putc('l');
    ssfn_putc('o');

    // 5. Hang forever
    while (1) asm volatile ("hlt");
}