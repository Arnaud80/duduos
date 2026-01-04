#include <efi.h>
#include <efilib.h>

EFI_STATUS efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    InitializeLib(ImageHandle, SystemTable);  // <-- THIS IS REQUIRED

    Print(L"Hello World from Hello! Press any key to continue...\r\n");

    // Now wait for a key — this works reliably after InitializeLib
    EFI_INPUT_KEY Key;
    uefi_call_wrapper(ST->ConIn->Reset, 2, ST->ConIn, FALSE);

    while (uefi_call_wrapper(ST->ConIn->ReadKeyStroke, 2, ST->ConIn, &Key) == EFI_NOT_READY)
        ;  // Empty loop — waits forever until a key is pressed

    // Print the key info
    Print(L"Key pressed: ScanCode=%d, UnicodeChar=%d\r\n", Key.ScanCode, Key.UnicodeChar);
    Print(L"Waiting for 2 secondes ...\r\n");

    // *** ADD 2-SECOND DELAY HERE ***
    uefi_call_wrapper(BS->Stall, 1, 2000000);
    Print(L"Let's launch the Kernel now ...\r\n");

    return EFI_SUCCESS;
}