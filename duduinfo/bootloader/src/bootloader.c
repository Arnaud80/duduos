#include <efi.h>
#include <efilib.h>

// --- ELF Definitions ---
typedef UINT64 Elf64_Addr;
typedef UINT64 Elf64_Off;
typedef UINT16 Elf64_Half;
typedef UINT32 Elf64_Word;
typedef UINT64 Elf64_Xword;

#define EI_NIDENT 16

// Defines the Elf64_Ehdr structure, which represents the ELF file header for 64-bit executables.
typedef struct {
    unsigned char e_ident[EI_NIDENT]; // Array of 16 bytes for ELF magic number and other identification info.
    Elf64_Half    e_type;             // File type (e.g., executable, shared object).
    Elf64_Half    e_machine;          // Target machine architecture.
    Elf64_Word    e_version;          // ELF version.
    Elf64_Addr    e_entry;            // Virtual address of the entry point.
    Elf64_Off     e_phoff;            // Offset to the program header table.
    Elf64_Off     e_shoff;            // Offset to the section header table.
    Elf64_Word    e_flags;            // Processor-specific flags.
    Elf64_Half    e_ehsize;           // Size of this header.
    Elf64_Half    e_phentsize;        // Size of each program header entry.
    Elf64_Half    e_phnum;            // Number of program header entries.
    Elf64_Half    e_shentsize;        // Size of each section header entry.
    Elf64_Half    e_shnum;            // Number of section header entries.
    Elf64_Half    e_shstrndx;         // Index of the section header string table.
} Elf64_Ehdr;

// Defines the Elf64_Phdr structure for program headers in the ELF file.
typedef struct {
    Elf64_Word    p_type;   // Segment type (e.g., loadable segment).
    Elf64_Word    p_flags;  // Segment flags (e.g., executable, writable).
    Elf64_Off     p_offset; // Offset in the file where the segment starts.
    Elf64_Addr    p_vaddr;  // Virtual address where the segment should be loaded.
    Elf64_Addr    p_paddr;  // Physical address (often ignored in modern systems).
    Elf64_Xword   p_filesz; // Size of the segment in the file.
    Elf64_Xword   p_memsz; // Size of the segment in memory (may be larger for BSS sections).
    Elf64_Xword   p_align; // Alignment requirement for the segment.
} Elf64_Phdr;

// Defines a Framebuffer struct to pass graphics information to the kernel.
typedef struct {
    void* BaseAddress;        // Pointer to the framebuffer memory.
    UINT64 BufferSize;        // Total size of the framebuffer.
    UINT32 Width;             // Screen width in pixels.
    UINT32 Height;            // Screen height in pixels.
    UINT32 PixelsPerScanLine; // Number of pixels per horizontal line (may include padding).
} Framebuffer;

// BootInfo structure to pass system information to the kernel.
typedef struct {
    Framebuffer fb;
    void* MemoryMap;            // Pointer to the start of the memory map array
    uint64_t MapSize;           // Total size of the map in bytes
    uint64_t MapKey;            // A unique ID required by UEFI to exit boot services
    uint64_t DescriptorSize;    // Size of one entry in the map (it varies by firmware!)
    uint32_t DescriptorVersion; // The version of the descriptor structure
    void* ACPI;                 // Pointer to ACPI Root System Description Pointer (Power/CPU info)
    void* SMBIOS;               // Pointer to System Management BIOS (Model Name, Serial #, Chassis)
} BootInfo;

// --- Helper: Load Kernel ELF ---
EFI_STATUS LoadKernel(EFI_HANDLE ImageHandle, void **KernelEntry) {
    EFI_STATUS Status;
    EFI_LOADED_IMAGE *LoadedImage;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem;
    EFI_FILE_HANDLE RootDir, KernelFile;
    UINTN FileSize = 0;
    void *KernelBuffer = NULL;

    // 1. Open the Kernel File
    Status = uefi_call_wrapper(BS->HandleProtocol, 3, ImageHandle, &LoadedImageProtocol, (void **)&LoadedImage);
    if (EFI_ERROR(Status)) return Status;

    Status = uefi_call_wrapper(BS->HandleProtocol, 3, LoadedImage->DeviceHandle, &gEfiSimpleFileSystemProtocolGuid, (void **)&FileSystem);
    if (EFI_ERROR(Status)) return Status;

    Status = uefi_call_wrapper(FileSystem->OpenVolume, 2, FileSystem, &RootDir);
    if (EFI_ERROR(Status)) return Status;

    Status = uefi_call_wrapper(RootDir->Open, 5, RootDir, &KernelFile, L"\\kernel.elf", EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(Status)) {
        Print(L"Error: Could not open \\kernel.elf\r\n");
        return Status;
    }

    // 2. Get File Size and Read into Buffer
    EFI_FILE_INFO *FileInfo;
    UINTN InfoSize = sizeof(EFI_FILE_INFO) + sizeof(CHAR16) * 255;
    uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData, InfoSize, (void **)&FileInfo);
    uefi_call_wrapper(KernelFile->GetInfo, 4, KernelFile, &gEfiFileInfoGuid, &InfoSize, FileInfo);
    FileSize = FileInfo->FileSize;
    uefi_call_wrapper(BS->FreePool, 1, FileInfo);

    Status = uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData, FileSize, &KernelBuffer);
    if (EFI_ERROR(Status)) return Status;

    Status = uefi_call_wrapper(KernelFile->Read, 3, KernelFile, &FileSize, KernelBuffer);
    uefi_call_wrapper(KernelFile->Close, 1, KernelFile);
    uefi_call_wrapper(RootDir->Close, 1, RootDir);

    // 3. Parse ELF
    Elf64_Ehdr *Ehdr = (Elf64_Ehdr *)KernelBuffer;
    if (Ehdr->e_ident[0] != 0x7F || Ehdr->e_ident[1] != 'E') {
        Print(L"Error: Invalid ELF Header\r\n");
        return EFI_LOAD_ERROR;
    }

    // 4. Load Segments
    Elf64_Phdr *Phdr = (Elf64_Phdr *)((UINT8 *)KernelBuffer + Ehdr->e_phoff);
    for (Elf64_Half i = 0; i < Ehdr->e_phnum; i++, Phdr++) {
        if (Phdr->p_type != 1) continue; // Only process PT_LOAD

        // Skip segments at 0x0 (likely headers) to avoid NULL pointer allocation errors
        if (Phdr->p_vaddr == 0) continue;

        UINTN NumPages = (Phdr->p_memsz + EFI_PAGE_SIZE - 1) / EFI_PAGE_SIZE;
        void *LoadAddr = (void *)Phdr->p_vaddr;

        // Force allocation at the specific address defined in the ELF
        Status = uefi_call_wrapper(BS->AllocatePages, 4, AllocateAddress, EfiLoaderCode, NumPages, &LoadAddr);
        if (EFI_ERROR(Status)) {
            Print(L"Error: Could not allocate memory at 0x%lx\r\n", LoadAddr);
            return Status;
        }

        // Copy Data
        CopyMem(LoadAddr, (UINT8 *)KernelBuffer + Phdr->p_offset, Phdr->p_filesz);
        
        // Zero out BSS (if memory size > file size)
        if (Phdr->p_memsz > Phdr->p_filesz) {
            SetMem((UINT8 *)LoadAddr + Phdr->p_filesz, Phdr->p_memsz - Phdr->p_filesz, 0);
        }
    }

    *KernelEntry = (void *)Ehdr->e_entry;
    uefi_call_wrapper(BS->FreePool, 1, KernelBuffer);
    return EFI_SUCCESS;
}

/* Check for ACPI 2.0+ Table (Preferred) */
/* GUID: { 0x8868e871, 0xe4f1, 0x11d3, {0xbc, 0x22, 0x00, 0x80, 0xc7, 0x3c, 0x88, 0x81} } */
int IsAcpi2Guid(EFI_GUID *g) {
    if (g->Data1 != 0x8868e871) return 0;
    if (g->Data2 != 0xe4f1)     return 0;
    if (g->Data3 != 0x11d3)     return 0;
    if (g->Data4[0] != 0xbc || g->Data4[1] != 0x22) return 0;
    return 1;
}

/* Check for ACPI 1.0 Table (Fallback for older hardware/emulators) */
/* GUID: { 0xeb9d2d30, 0x2d88, 0x11d3, {0x9a, 0x16, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d} } */
int IsAcpiV1Guid(EFI_GUID *g) {
    if (g->Data1 != 0xeb9d2d30) return 0;
    if (g->Data2 != 0x2d88)     return 0;
    if (g->Data3 != 0x11d3)     return 0;
    if (g->Data4[0] != 0x9a || g->Data4[1] != 0x16) return 0;
    return 1;
}

// Return true if the GUID matches the SMBIOS GUID
int IsSmbiosV2Guid(EFI_GUID *g) {
    // SMBIOS v2 GUID: { 0xeb9d2d31, 0x2d88, 0x11d3, {0x9a, 0x16, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d} }
    if (g->Data1 != 0xeb9d2d31) return 0;
    if (g->Data2 != 0x2d88) return 0;
    if (g->Data3 != 0x11d3) return 0;
    // Check first 2 bytes of Data4 array
    if (g->Data4[0] != 0x9a || g->Data4[1] != 0x16) return 0;
    return 1; // It's a match!
}

//#define SMBIOS3_TABLE_GUID { 0xF2FD1544, 0x9794, 0x4A2C, {0x99, 0x2E, 0xE5, 0xBB, 0xCF, 0x20, 0xE3, 0x94} }
// Return true if the GUID matches the SMBIOS GUID
int IsSmbiosV3Guid(EFI_GUID *g) {
    // SMBIOS3_TABLE_GUID { 0xF2FD1544, 0x9794, 0x4A2C, {0x99, 0x2E, 0xE5, 0xBB, 0xCF, 0x20, 0xE3, 0x94} }
    if (g->Data1 != 0xF2FD1544) return 0;
    if (g->Data2 != 0x9794) return 0;
    if (g->Data3 != 0x4A2C) return 0;
    // Check first 2 bytes of Data4 array
    if (g->Data4[0] != 0x99 || g->Data4[1] != 0x2E) return 0;
    return 1; // It's a match!
}

/*UEFI REF GUIDS:
ID,Full GUID String,Human-Readable Name
0,A7717414-C616-4977-9420-844712A735BF,EFI_CERT_TYPE_RSA2048_SHA256_GUID
1,FC1BCDB0-7D31-49AA-936A-A4600D9DD083,EFI_CRC32_GUIDED_SECTION_EXTRACTION_GUID
2,EE4E5898-3914-4259-9D6E-DC7BD79403CF,LZMA_CUSTOM_DECOMPRESS_GUID
3,05AD34BA-6F02-4214-952E-4DA0398E2BB9,DXE_SERVICES_TABLE_GUID
4,7739F24C-93D7-11D4-9A3A-0090273FC14D,HOB_LIST_GUID
5,4C19049F-4137-4DD3-9C10-8B97A83FFDFA,EFI_MEMORY_TYPE_INFORMATION_GUID
6,49152E77-1ADA-4764-B7A2-7AFEFED95E8B,EFI_DEBUG_IMAGE_INFO_TABLE_GUID
7,4E28CA50-D582-44AC-A11F-E3D56526DB34,EFI_MEMORY_ATTRIBUTES_TABLE_GUID
8,EB9D2D31-2D88-11D3-9A16-0090273FC14D,SMBIOS_TABLE_GUID (v2.x)
9,EB9D2D30-2D88-11D3-9A16-0090273FC14D,ACPI_TABLE_GUID (v1.0)
10,8868E871-E4F1-11D3-BC22-0080C73C8881,ACPI_20_TABLE_GUID (v2.0+)
11,DBA6A7E3-BB57-4BE7-8AF8-D578DB7E5687,EFI_TSC_FREQUENCY_GUID
12,1878F400-DCDB-4F5E-8B2D-85714ACA2C90,EFI_IMAGE_EXECUTION_TABLE_GUID
13,1E2ED096-30E2-4254-BD89-863BBEF82325,EFI_JSON_CONFIG_DATA_TABLE_GUID
14,B122A263-3661-4F68-9929-78F8B0D62180,EFI_SYSTEM_RESOURCE_TABLE_GUID (ESRT)
15,DCFA911D-26EB-469F-A220-38B7DC461220,EFI_SYSTEM_RESOURCE_TABLE_GUID (Alternative)
16,880AACA3-4ADC-4A04-9079-B747340825E5,EFI_PROPERTIES_TABLE_GUID
17,D719B2CB-3D3A-4596-A3BC-DAD00E67656F,EFI_RT_PROPERTIES_TABLE_GUID
*/

// Helper to find ACPI/SMBIOS in the System Configuration Table
// Don't work the, to check
void* FindConfigurationTable(EFI_SYSTEM_TABLE *SystemTable, EFI_GUID *Guid) {
    for (UINTN i = 0; i < SystemTable->NumberOfTableEntries; i++) {
        if (CompareGuid(&SystemTable->ConfigurationTable[i].VendorGuid, Guid)) {
            return SystemTable->ConfigurationTable[i].VendorTable;
        }
    }
    return NULL;
}

void* FindSmbiosV2ConfigurationTable(EFI_SYSTEM_TABLE *SystemTable) {
    for (UINTN i = 0; i < SystemTable->NumberOfTableEntries; i++) {
        if (IsSmbiosV2Guid(&SystemTable->ConfigurationTable[i].VendorGuid)) {
            Print(L"Found SMBIOS v2 at Table Index %d\r\n", i);
            return SystemTable->ConfigurationTable[i].VendorTable;
        }
    }
    Print(L"SMBIOS v2 Table not found\r\n");
    return NULL;
}

void* FindSmbiosV3ConfigurationTable(EFI_SYSTEM_TABLE *SystemTable) {
    for (UINTN i = 0; i < SystemTable->NumberOfTableEntries; i++) {
        if (IsSmbiosV3Guid(&SystemTable->ConfigurationTable[i].VendorGuid)) {
            Print(L"Found SMBIOS v3 at Table Index %d\r\n", i);
            return SystemTable->ConfigurationTable[i].VendorTable;
        }
    }
    Print(L"SMBIOS v3 Table not found\r\n");
    return NULL;
}

void* FindAcpiV1ConfigurationTable(EFI_SYSTEM_TABLE *SystemTable) {
    for (UINTN i = 0; i < SystemTable->NumberOfTableEntries; i++) {
        if (IsAcpiV1Guid(&SystemTable->ConfigurationTable[i].VendorGuid)) {
            Print(L"Found ACPI v1 at Table Index %d\r\n", i);
            return SystemTable->ConfigurationTable[i].VendorTable;
        }
    }
    Print(L"ACPI v1 Table not found\r\n");
    return NULL;
}

void DebugDumpConfigTables(EFI_SYSTEM_TABLE *SystemTable) {
    Print(L"--- EFI SYSTEM TABLES ---\r\n");
    // Vérification manuelle des GUIDs connus pour afficher un nom
        EFI_GUID smbios2 = SMBIOS_TABLE_GUID;
        EFI_GUID smbios3 = SMBIOS3_TABLE_GUID;
        EFI_GUID acpi2   = ACPI_20_TABLE_GUID;
        Print(L"REF GUID SMBIOS2_TABLE_GUID: %g\r\n", &smbios2);
        Print(L"REF GUID SMBIOS3_TABLE_GUID: %g\r\n", &smbios3);
        Print(L"REF GUID ACPI_20_TABLE_GUID: %g\r\n", &acpi2);
        
    for (UINTN i = 0; i < SystemTable->NumberOfTableEntries; i++) {
        EFI_GUID *guid = &SystemTable->ConfigurationTable[i].VendorGuid;
        
        Print(L"Table %d: %g -> ", i, guid);
        
        if(IsSmbiosV2Guid(guid)) Print(L"[SMBIOS v2]");
        else if(IsSmbiosV3Guid(guid)) Print(L"[SMBIOS v3]");
        else if(IsAcpi2Guid(guid)) Print(L"[ACPI 2.0]");
        else Print(L"[Inconnu]");

        Print(L"\r\n");
    }
    Print(L"--------------------------------------\r\n");
    
    // Attendre une touche pour avoir le temps de lire
    //WaitForSingleEvent(SystemTable->ConIn->WaitForKey, 0);
}

EFI_STATUS efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    InitializeLib(ImageHandle, SystemTable);
    
    // 1. Setup Graphics (GOP)
    EFI_GUID gopGuid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
    EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
    if (EFI_ERROR(uefi_call_wrapper(BS->LocateProtocol, 3, &gopGuid, NULL, (void**)&gop))) {
        Print(L"Error: GOP not found\r\n");
        return EFI_UNSUPPORTED;
    }

    Framebuffer fb;
    fb.BaseAddress = (void*)gop->Mode->FrameBufferBase;
    fb.BufferSize = gop->Mode->FrameBufferSize;
    fb.Width = gop->Mode->Info->HorizontalResolution;
    fb.Height = gop->Mode->Info->VerticalResolution;
    fb.PixelsPerScanLine = gop->Mode->Info->PixelsPerScanLine;

    /* 2. PREPARE BOOT INFO */
    BootInfo* info;
    uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData, sizeof(BootInfo), (void**)&info);
    
    // Fill Framebuffer info
    info->fb.BaseAddress = (void*)gop->Mode->FrameBufferBase;
    info->fb.BufferSize = gop->Mode->FrameBufferSize;
    info->fb.Width = gop->Mode->Info->HorizontalResolution;
    info->fb.Height = gop->Mode->Info->VerticalResolution;
    info->fb.PixelsPerScanLine = gop->Mode->Info->PixelsPerScanLine;

    /* 3. DETECT HARDWARE POINTERS (ACPI / SMBIOS) */
    EFI_GUID Acpi2Guid = ACPI_20_TABLE_GUID;
    EFI_GUID SmbiosGuid = SMBIOS_TABLE_GUID;

    DebugDumpConfigTables(SystemTable);
    
    info->ACPI = FindAcpiV1ConfigurationTable(SystemTable);
    //info->SMBIOS = FindSmbiosV3ConfigurationTable(SystemTable);
    info->SMBIOS = FindSmbiosV2ConfigurationTable(SystemTable);

    // 4. Load Kernel
    void *KernelEntry = NULL;
    if (EFI_ERROR(LoadKernel(ImageHandle, &KernelEntry))) {
        Print(L"Kernel Load Failed. Press any key to exit.\r\n");
        WaitForSingleEvent(ST->ConIn->WaitForKey, 0);
        return EFI_LOAD_ERROR;
    }

    Print(L"Kernel loaded at 0x%lx\r\n", KernelEntry);
    Print(L"Screen: %dx%d\r\n", fb.Width, fb.Height);
    Print(L"Press any key to boot kernel...\r\n");

    /* 5. GET MEMORY MAP (Crucial for RAM detection) */
    info->MapSize = 0;
    info->MemoryMap = NULL;
    
    // Get Size
    uefi_call_wrapper(BS->GetMemoryMap, 5, &info->MapSize, info->MemoryMap, &info->MapKey, &info->DescriptorSize, &info->DescriptorVersion);
    info->MapSize += info->DescriptorSize * 2; // Safety buffer
    
    // Allocate Buffer
    uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData, info->MapSize, (void **)&info->MemoryMap);
    
    // Get Actual Map
    uefi_call_wrapper(BS->GetMemoryMap, 5, &info->MapSize, info->MemoryMap, &info->MapKey, &info->DescriptorSize, &info->DescriptorVersion);

    // 6. Wait for Key (Optional, good for debugging)
    WaitForSingleEvent(ST->ConIn->WaitForKey, 0);

    // 7. Exit Boot Services
    UINTN MapSize = 0, MapKey, DescriptorSize;
    UINT32 DescriptorVersion;
    EFI_MEMORY_DESCRIPTOR *MemoryMap = NULL;

    // Get Memory Map Size
    uefi_call_wrapper(BS->GetMemoryMap, 5, &MapSize, MemoryMap, &MapKey, &DescriptorSize, &DescriptorVersion);
    MapSize += DescriptorSize * 2; // Add safety margin
    uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData, MapSize, (void **)&MemoryMap);
    
    // Get Actual Map
    uefi_call_wrapper(BS->GetMemoryMap, 5, &MapSize, MemoryMap, &MapKey, &DescriptorSize, &DescriptorVersion);

    /* 6. EXIT BOOT SERVICES */
    SystemTable->BootServices->ExitBootServices(ImageHandle, info->MapKey);

    // 8. Jump to Kernel
    typedef void (*KernelStart)(BootInfo* info);
    KernelStart start = (KernelStart)KernelEntry;
    start(info);

    return EFI_SUCCESS;
}