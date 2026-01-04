#include <efi.h>
#include <efilib.h>

// --- ELF Definitions ---
typedef UINT64 Elf64_Addr;
typedef UINT64 Elf64_Off;
typedef UINT16 Elf64_Half;
typedef UINT32 Elf64_Word;
typedef UINT64 Elf64_Xword;

#define EI_NIDENT 16
typedef struct {
    unsigned char e_ident[EI_NIDENT];
    Elf64_Half    e_type;
    Elf64_Half    e_machine;
    Elf64_Word    e_version;
    Elf64_Addr    e_entry;
    Elf64_Off     e_phoff;
    Elf64_Off     e_shoff;
    Elf64_Word    e_flags;
    Elf64_Half    e_ehsize;
    Elf64_Half    e_phentsize;
    Elf64_Half    e_phnum;
    Elf64_Half    e_shentsize;
    Elf64_Half    e_shnum;
    Elf64_Half    e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    Elf64_Word    p_type;
    Elf64_Word    p_flags;
    Elf64_Off     p_offset;
    Elf64_Addr    p_vaddr;
    Elf64_Addr    p_paddr;
    Elf64_Xword   p_filesz;
    Elf64_Xword   p_memsz;
    Elf64_Xword   p_align;
} Elf64_Phdr;

// --- Shared Framebuffer Struct ---
typedef struct {
    void* BaseAddress;
    UINT64 BufferSize;
    UINT32 Width;
    UINT32 Height;
    UINT32 PixelsPerScanLine;
} Framebuffer;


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

    // 2. Load Kernel
    void *KernelEntry = NULL;
    if (EFI_ERROR(LoadKernel(ImageHandle, &KernelEntry))) {
        Print(L"Kernel Load Failed. Press any key to exit.\r\n");
        WaitForSingleEvent(ST->ConIn->WaitForKey, 0);
        return EFI_LOAD_ERROR;
    }

    Print(L"Kernel loaded at 0x%lx\r\n", KernelEntry);
    Print(L"Screen: %dx%d\r\n", fb.Width, fb.Height);
    Print(L"Press any key to boot kernel...\r\n");

    // 3. Wait for Key (Optional, good for debugging)
    WaitForSingleEvent(ST->ConIn->WaitForKey, 0);

    // 4. Exit Boot Services
    UINTN MapSize = 0, MapKey, DescriptorSize;
    UINT32 DescriptorVersion;
    EFI_MEMORY_DESCRIPTOR *MemoryMap = NULL;

    // Get Memory Map Size
    uefi_call_wrapper(BS->GetMemoryMap, 5, &MapSize, MemoryMap, &MapKey, &DescriptorSize, &DescriptorVersion);
    MapSize += DescriptorSize * 2; // Add safety margin
    uefi_call_wrapper(BS->AllocatePool, 3, EfiLoaderData, MapSize, (void **)&MemoryMap);
    
    // Get Actual Map
    uefi_call_wrapper(BS->GetMemoryMap, 5, &MapSize, MemoryMap, &MapKey, &DescriptorSize, &DescriptorVersion);

    // Exit
    if (EFI_ERROR(uefi_call_wrapper(BS->ExitBootServices, 2, ImageHandle, MapKey))) {
        Print(L"Error: Could not exit boot services.\r\n");
        while(1);
    }

    // 5. Jump to Kernel
    typedef void (*KernelStart)(Framebuffer* buffer);
    KernelStart start = (KernelStart)KernelEntry;
    start(&fb);

    return EFI_SUCCESS;
}