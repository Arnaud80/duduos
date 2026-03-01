#include <stdint.h>
#include <stddef.h>
#include <efi.h>
#include <efidef.h>

#define SSFN_CONSOLEBITMAP_TRUECOLOR   // Use 32-bit color
#include <ssfn.h>

extern char _binary_font_unifont_17_0_03_sfn_start[];

typedef struct {
    void* BaseAddress;
    uint64_t BufferSize;
    uint32_t Width;
    uint32_t Height;
    uint32_t PixelsPerScanLine;
} Framebuffer;

// BootInfo structure to pass system information to the kernel.
typedef struct {
    Framebuffer fb;
    void* MemoryMap;            // Pointer to the start of the memory map array
    uint64_t MapSize;           // Total size of the map in bytes
    uint64_t MapKey;            // A unique ID required by UEFI to exit boot services
    uint64_t DescriptorSize;    // Size of one entry in the map (it varies by firmware!)
    uint32_t DescriptorVersion; // The version of the descriptor structure
    void* RSDP;                 // Pointer to ACPI Root System Description Pointer (Power/CPU info)
    void* SMBIOS;               // Pointer to System Management BIOS (Model Name, Serial #, Chassis)
} BootInfo;

/* Structure de l'Entry Point SMBIOS 3.0 (64-bit) */
typedef struct {
    char        Anchor[5];         // Signature "_SM3_" (0x5F 0x53 0x4D 0x33 0x5F)
    uint8_t     Checksum;          // Somme de contrôle de l'Entry Point
    uint8_t     Length;            // Longueur de cette structure (généralement 0x18 = 24 octets)
    uint8_t     MajorVersion;      // ex: 3
    uint8_t     MinorVersion;      // ex: 0
    uint8_t     DocRev;            // Révision du document
    uint8_t     EntryPointRev;     // Révision de l'Entry Point (doit être 0x01)
    uint8_t     Reserved;          // Réservé, doit être 0
    uint32_t    TableMaximumSize;  // Taille totale des tables SMBIOS
    uint64_t    TableAddress;      // <--- ADRESSE PHYSIQUE 64-BITS vers les tables réelles
} SMBIOS_V3;

typedef struct {
    char        Anchor[4];           // " _SM_" (0x5F 0x53 0x4D 0x5F)
    uint8_t     Checksum;            // Checksum de l'Entry Point entier
    uint8_t     Length;              // Longueur de l'Entry Point (0x1F = 31 octets)
    uint8_t     MajorVersion;        // ex: 2
    uint8_t     MinorVersion;        // ex: 8
    uint16_t    MaxStructureSize;    // Taille de la plus grande structure
    uint8_t     EntryPointRevision;  // Révision de l'Entry Point
    uint8_t     FormattedArea[5];    // Réservé
    
    /* --- INTERMEDIATE (DMI) SECTION --- */
    char        IntermediateAnchor[5]; // "_DMI_" (0x5F 0x44 0x4D 0x49 0x5F)
    uint8_t     IntermediateChecksum;  // Checksum de la section intermédiaire
    uint16_t    TableLength;           // Longueur totale des tables
    uint32_t    TableAddress;          // <--- ATTENTION : ADRESSE 32-BITS
    uint16_t    StructureCount;        // Nombre total de structures
    uint8_t     BcdRevision;           // Révision SMBIOS en BCD
} SMBIOS_V2;

// En-tête commun à toutes les structures SMBIOS
typedef struct {
    uint8_t Type;
    uint8_t Length;
    uint16_t Handle;
} SMBIOS_HEADER;

// Structure spécifique pour le Type 1 (System Information)
typedef struct {
    SMBIOS_HEADER Header;
    uint8_t ManufacturerStrIdx; // Index de la chaîne (ex: 1)
    uint8_t ProductNameStrIdx;  // Index de la chaîne (ex: 2)
    uint8_t VersionStrIdx;
    uint8_t SerialNumberStrIdx;
    uint8_t UUID[16];
    uint8_t WakeUpType;
    uint8_t SKUNumberStrIdx;
    uint8_t FamilyStrIdx;
} SYSTEM_INFORMATION;

// SMBIOSV3 structure retrieval function
// Type structure reference:
// https://www.dmtf.org/sites/default/files/standards/documents/DSP0134_3.9.0.pdf
void* get_smbiosV3_structure(uint64_t table_address, uint64_t max_size, uint8_t target_type) {
    uint8_t* ptr = (uint8_t*)table_address;
    uint8_t* end = ptr + max_size;

    while (ptr < end) {
        SMBIOS_HEADER* hdr = (SMBIOS_HEADER*)ptr;

        // Are we at the end of the structures?
        if (hdr->Type == 127) return NULL;

        // Is this the structure we are looking for?
        if (hdr->Type == target_type) {
            return (void*)ptr; // Trouvé !
        }
        
        // 1. Jump to the next structure
        ptr += hdr->Length;

        // 2. Skip the string heap section
        // Look for the double-null terminator (\0\0)
        while (ptr < end) {
            if (ptr[0] == 0 && ptr[1] == 0) {
                ptr += 2; // Skip the two nulls
                break; 
            }
            ptr++;
        }
    }
    return NULL; // Not found
}

// SMBIOSV2 structure retrieval function
// Type structure reference:
// https://www.dmtf.org/sites/default/files/standards/documents/DSP0134_3.9.0.pdf
void* get_smbiosV2_structure(uint64_t table_address, uint16_t table_length, uint16_t structure_count, uint8_t target_type) {
    uint8_t* ptr = (uint8_t*)table_address;
    uint8_t* end = ptr + table_length;

    while (ptr < end) {
        SMBIOS_HEADER* hdr = (SMBIOS_HEADER*)ptr;

        // Are we at the end of the structures?
        if (hdr->Type == structure_count) return NULL;

        // Is this the structure we are looking for?
        if (hdr->Type == target_type) {
            return (void*)ptr; // Trouvé !
        }
        
        // 1. Jump to the next structure
        ptr += hdr->Length;

        // 2. Skip the string heap section
        // Look for the double-null terminator (\0\0)
        while (ptr < end) {
            if (ptr[0] == 0 && ptr[1] == 0) {
                ptr += 2; // Skip the two nulls
                break; 
            }
            ptr++;
        }
    }
    return NULL; // Not found
}

const char* get_smbios_string(SMBIOS_HEADER* hdr, uint8_t string_index) {
    if (string_index == 0) return "Unknown";

    // Pointer juste après la structure formatée
    const char* str = (const char*)((uint8_t*)hdr + hdr->Length);

    // On avance de (index - 1) chaînes
    for (int i = 1; i < string_index; i++) {
        // Avancer jusqu'au prochain \0
        while (*str != 0) str++;
        str++; // Sauter le \0
    }
    return str;
}

void kprint(char *str) {
    while (*str) {
        if (*str == '\n') {
            ssfn_dst.y += 16; // Move down by 16 pixels (assuming font height)
            ssfn_dst.x = 0;   // Move the cursor to the start of the line
        } else {
            ssfn_putc((uint32_t)(*str));
        }
        str++;
    }
}

void kprintn(char *str, uint8_t len) {
    for(uint8_t i=0;i<len;i++) {
        if (str[i] == '\n') {
            ssfn_dst.y += 16; // Move down by 16 pixels (assuming font height)
            ssfn_dst.x = 0;   // Move the cursor to the start of the line
        } else {
            ssfn_putc((uint32_t)(str[i]));
        }
    }
}

char* itostr(uint64_t value, char* buffer, int base) {
    char* ptr = buffer;
    char* ptr1 = buffer;
    char tmp_char;
    uint64_t tmp_value;

    // Handle 0 explicitly
    if (value == 0) {
        *ptr++ = '0';
        *ptr = '\0';
        return buffer;
    }

    // Convert to string
    while (value != 0) {
        tmp_value = value % base;
        if (tmp_value < 10)
            *ptr++ = '0' + tmp_value;
        else
            *ptr++ = 'a' + (tmp_value - 10);
        value /= base;
    }
    *ptr-- = '\0';

    // Reverse the string
    while (ptr1 < ptr) {
        tmp_char = *ptr;
        *ptr-- = *ptr1;
        *ptr1++ = tmp_char;
    }
    return buffer;
}

/* 1. CPU DETECTION (CPUID) */
void print_cpu_vendor() {
    static char vendor[13];
    uint32_t eax, ebx, ecx, edx;
    
    // EAX=0: Get Vendor ID
    asm volatile ("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(0));
    
    // Copy registers to string
    *(uint32_t*)&vendor[0] = ebx;
    *(uint32_t*)&vendor[4] = edx;
    *(uint32_t*)&vendor[8] = ecx;
    vendor[12] = '\0';

    kprint("CPU: ");
    kprint(vendor);
    kprint("\n");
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
        if (type == EfiConventionalMemory || type == EfiLoaderCode || type == EfiLoaderData || type == EfiBootServicesCode || type == EfiBootServicesData) {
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
    ssfn_dst.fg = 0xFFFFFFFF;               // font color (White)

    // --- DISPLAY HARDWARE INFO ---

    // 1. CPU
    print_cpu_vendor();

    // 2. RAM
    uint64_t ram = get_total_memory(info);
    // (You will need a helper function to print numbers, e.g., itoa)
    kprint("RAM: ");
    char *str_ram;
    itostr(ram / (1024 * 1024), str_ram, 10);
    kprint(str_ram);
    kprint(" MB\n");

    // 3. SMBIOS / Computer Model
    if(info->SMBIOS == NULL) {
        kprint("No SMBIOS information available.\n");
        return;
    } else
    {
        // Print the SMBIOS information
        char* str;
        
        /* CODE FOR SMBIOS V3 
        SMBIOS_V3* smbios=info->SMBIOS;
        kprint("SMBIOS detected with anchor ");
        kprintn(smbios->Anchor, sizeof(smbios->Anchor));
        kprint(", version ");
        kprintn(itostr(smbios->MajorVersion, str, 10), 1);
        kprint(".");
        kprintn(itostr(smbios->MinorVersion, str, 10), 1);
        kprint("\n");

        // Search for System Information (Type 1)
        SYSTEM_INFORMATION* sys_info = (SYSTEM_INFORMATION*)get_smbiosV3_structure(
            smbios->TableAddress, 
            smbios->TableMaximumSize, 
            1 // Type 1 = System Info
        );
        */

        // CODE FOR SMBIOS V2
        SMBIOS_V2* smbios=info->SMBIOS;
        kprint("SMBIOS detected with anchor ");
        kprintn(smbios->Anchor, sizeof(smbios->Anchor));
        kprint(", version ");
        kprintn(itostr(smbios->MajorVersion, str, 10), 1);
        kprint(".");
        kprintn(itostr(smbios->MinorVersion, str, 10), 1);
        kprint("\n");

        // Search for System Information (Type 1)
        SYSTEM_INFORMATION* sys_info = (SYSTEM_INFORMATION*)get_smbiosV2_structure(
            smbios->TableAddress, 
            smbios->TableLength,
            smbios->StructureCount,
            1 // Type 1 = System Info
        );

        if (sys_info) {
            kprint("System Information Found from SMBIOS V2.1:\n");

            // Retrieve and print Manufacturer and Product Name
            const char* manufacturer = get_smbios_string(&sys_info->Header, sys_info->ManufacturerStrIdx);
            const char* product = get_smbios_string(&sys_info->Header, sys_info->ProductNameStrIdx);
            const char* family = get_smbios_string(&sys_info->Header, sys_info->FamilyStrIdx);

            kprint("  Manufacturer: "); kprint((char*)manufacturer); kprint("\n");
            kprint("  Product: ");      kprint((char*)product);      kprint("\n");
            kprint("  Family: ");       kprint((char*)family);       kprint("\n");
            
        } else {
            kprint("System Information structure not found.\n");
        }
    }

    // 5. Hang forever
    while (1) asm volatile ("hlt");
}