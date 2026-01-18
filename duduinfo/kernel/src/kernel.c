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

typedef struct {
    Framebuffer fb;
    void* MemoryMap;
    uint64_t MapSize;
    uint64_t MapKey;
    uint64_t DescriptorSize;
    uint32_t DescriptorVersion;
    void* RSDP;      // ACPI Pointer (Advanced Power Management)
    void* SMBIOS;    // SMBIOS Pointer (Computer Model, Serial Number)
} BootInfo;

/* 1. CPU DETECTION (CPUID) */
void detect_cpu() {
    char vendor[13];
    uint32_t eax, ebx, ecx, edx;
    
    // EAX=0: Get Vendor ID
    asm volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(0));
    
    // Copy registers to string
    *(uint32_t*)&vendor[0] = ebx;
    *(uint32_t*)&vendor[4] = edx;
    *(uint32_t*)&vendor[8] = ecx;
    vendor[12] = '\0';

    ssfn_putc('\n');
    ssfn_putc('C'); ssfn_putc('P'); ssfn_putc('U'); ssfn_putc(':'); ssfn_putc(' ');
    for(int i=0; i<12; i++) ssfn_putc(vendor[i]);
}

/* 2. RAM DETECTION (Parse UEFI Memory Map) */
uint64_t get_total_memory(BootInfo* info) {
    uint64_t total_ram = 0;
    uint8_t* map = (uint8_t*)info->MemoryMap;
    uint8_t* end = map + info->MapSize;
    
    while (map < end) {
        // EFI_MEMORY_DESCRIPTOR layout (Simplified)
        // Offset 0: Type (uint32)
        // Offset 8: Physical Start (uint64)
        // Offset 24: NumberOfPages (uint64)
        
        uint32_t type = *(uint32_t*)(map);
        uint64_t num_pages = *(uint64_t*)(map + 24);
        
        // Type 7 = EfiConventionalMemory (Usable RAM)
        // Type 1/2/3/4 = Loader Code/Data/Boot Services (Also RAM, currently in use)
        if (type == 7 || type == 1 || type == 2 || type == 3 || type == 4) {
            total_ram += num_pages * 4096; // 4KB per page
        }
        
        map += info->DescriptorSize;
    }
    return total_ram;
}

void _start(BootInfo* info) {
    // 1. Disable interrupts immediately
    // We have no IDT (Interrupt Descriptor Table) yet, so any interrupt would crash the CPU.
    asm volatile ("cli");

    // 2. Safety check
    if (info == 0 || info->fb.BaseAddress == 0) {
        while (1) asm volatile ("hlt");
    }

    uint32_t* screen = (uint32_t*)info->fb.BaseAddress;

    // 3. Clear Screen (Fill with Dark Gray)
    // Note: Format is usually BGRA or RGBA. 
    for (uint32_t y = 0; y < info->fb.Height; y++) {
        for (uint32_t x = 0; x < info->fb.Width; x++) {
            uint64_t index = (uint64_t)y * info->fb.PixelsPerScanLine + x;
            screen[index] = 0xFF202020; // Dark Gray
        }
    }

    // Pointer to the font data (Variable defined from the linked font object)
    ssfn_src = (ssfn_font_t*)_binary_font_unifont_17_0_03_sfn_start;

    // Setup the destination (your framebuffer)
    ssfn_dst.ptr = info->fb.BaseAddress;                  // Your framebuffer address (e.g., from Multiboot)
    ssfn_dst.w = info->fb.Width;                 // Screen width
    ssfn_dst.h = info->fb.Height;                // Screen height
    ssfn_dst.p = info->fb.PixelsPerScanLine * 4; // Pitch (bytes per line) * 4 for 32-bit color
    ssfn_dst.x = 0;                         // Cursor X position
    ssfn_dst.y = 0;                         // Cursor Y position
    ssfn_dst.fg = 0xFFFFFFFF;               // Foreground color (White)

    // --- DISPLAY HARDWARE INFO ---

    // 1. CPU
    detect_cpu(); 

    // 2. RAM
    uint64_t ram = get_total_memory(info);
    // (You will need a helper function to print numbers, e.g., itoa)
    // printf("RAM: %d MB", ram / 1024 / 1024);

    // 3. SMBIOS / Computer Model
    if (info->SMBIOS != NULL) {
        // Parsing SMBIOS is complex (structs of structs). 
        // You start at this address and look for Type 1 (System Info).
        ssfn_putc('\n'); ssfn_putc('S'); ssfn_putc('M'); ssfn_putc('B'); ssfn_putc('I'); ssfn_putc('O'); ssfn_putc('S');
    }

    // 5. Hang forever
    while (1) asm volatile ("hlt");
}