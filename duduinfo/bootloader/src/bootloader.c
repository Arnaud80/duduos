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
    void* MemoryMap;
    uint64_t MapSize;
    uint64_t MapKey;
    uint64_t DescriptorSize;
    uint32_t DescriptorVersion;
    void* RSDP;      // ACPI Pointer (Advanced Power Management)
    void* SMBIOS;    // SMBIOS Pointer (Computer Model, Serial Number)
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

/* Helper to find ACPI/SMBIOS in the System Configuration Table */
void* FindConfigurationTable(EFI_SYSTEM_TABLE *SystemTable, EFI_GUID *Guid) {
    for (UINTN i = 0; i < SystemTable->NumberOfTableEntries; i++) {
        if (CompareGuid(&SystemTable->ConfigurationTable[i].VendorGuid, Guid)) {
            return SystemTable->ConfigurationTable[i].VendorTable;
        }
    }
    return NULL;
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
    
    info->RSDP = FindConfigurationTable(SystemTable, &Acpi2Guid);
    info->SMBIOS = FindConfigurationTable(SystemTable, &SmbiosGuid);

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