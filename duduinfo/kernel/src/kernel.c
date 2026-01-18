#include <stdint.h>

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

    uint32_t* screen = (uint32_t*)fb->BaseAddress;

    // 3. Clear Screen (Fill with Dark Gray)
    // Note: Format is usually BGRA or RGBA. 
    for (uint32_t y = 0; y < fb->Height; y++) {
        for (uint32_t x = 0; x < fb->Width; x++) {
            uint64_t index = (uint64_t)y * fb->PixelsPerScanLine + x;
            screen[index] = 0xFF202020; // Dark Gray
        }
    }

    // 4. Draw a Green Square at (100, 100)
    for (uint32_t y = 100; y < 300; y++) {
        for (uint32_t x = 100; x < 300; x++) {
            uint64_t index = (uint64_t)y * fb->PixelsPerScanLine + x;
            screen[index] = 0xFF00FF00; // Green
        }
    }

    // 5. Hang forever
    while (1) asm volatile ("hlt");
}