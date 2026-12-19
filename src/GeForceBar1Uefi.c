// SPDX-License-Identifier: GPL-3.0-or-later
/** T7500 PCI transaction followed by the separate ACPI handoff EFI. */
#include <Uefi.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>
#include <Protocol/MemoryAttribute.h>
#include <Protocol/Cpu.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include "Bar1Log.h"
#include "LegacyPageProtect.h"

EFI_STATUS EFIAPI RunAmdLinuxMapTransaction(IN EFI_HANDLE ImageHandle);

STATIC EFI_STATUS LaunchAcpiOverride(IN EFI_HANDLE ImageHandle) {
  EFI_STATUS Status;
  EFI_LOADED_IMAGE_PROTOCOL *LoadedImage = NULL;
  EFI_DEVICE_PATH_PROTOCOL *DevicePath = NULL;
  EFI_HANDLE ChildImage = NULL;
  UINTN ExitDataSize = 0;
  CHAR16 *ExitData = NULL;
  CONST CHAR16 *ChildPath = L"\\EFI\\T7500\\T7500AcpiOverride.efi";
  Status = gBS->OpenProtocol(ImageHandle, &gEfiLoadedImageProtocolGuid,
    (VOID **)&LoadedImage, ImageHandle, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL);
  if (EFI_ERROR(Status) || LoadedImage == NULL) return EFI_NOT_FOUND;
  DevicePath = FileDevicePath(LoadedImage->DeviceHandle, ChildPath);
  if (DevicePath == NULL) return EFI_OUT_OF_RESOURCES;
  Bar1LogPrint(L"Loading ACPI handoff stage: %s\n", ChildPath);
  Status = gBS->LoadImage(FALSE, ImageHandle, DevicePath, NULL, 0, &ChildImage);
  FreePool(DevicePath);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"ERROR: ACPI stage LoadImage failed: %r\n", Status);
    return Status;
  }
  Status = gBS->StartImage(ChildImage, &ExitDataSize, &ExitData);
  if (ExitData != NULL) FreePool(ExitData);
  Bar1LogPrint(L"ACPI handoff child returned: %r\n", Status);
  return Status;
}



/*
 * The legacy scanner checks the first 1 KiB of the EBDA and the BIOS
 * window. Clover may not have a page-table mapping for the EBDA page,
 * so scrub any valid writable RSDP there and protect the BIOS window
 * independently. EFI_MEMORY_RP is only an EFI page-table attribute.
 */
STATIC UINTN ScrubRsdpSignatures(
  IN EFI_PHYSICAL_ADDRESS Base,
  IN UINTN Length,
  IN BOOLEAN ZeroMatches
  )
{
  CONST UINT8 Signature[8] = { 'R', 'S', 'D', ' ', 'P', 'T', 'R', ' ' };
  UINTN Offset, I, Count = 0;
  volatile UINT8 *Window = (volatile UINT8 *)(UINTN)Base;

  for (Offset = 0; Offset + 20 <= Length; Offset += 16) {
    UINT8 Sum = 0;
    UINT8 Copy[20];
    BOOLEAN Match = TRUE;
    for (I = 0; I < sizeof(Signature); ++I) {
      if (Window[Offset + I] != Signature[I]) {
        Match = FALSE;
        break;
      }
    }
    if (!Match) continue;
    for (I = 0; I < sizeof(Copy); ++I) {
      Copy[I] = Window[Offset + I];
      Sum = (UINT8)(Sum + Copy[I]);
    }
    if (Sum != 0) continue;

    // A valid legacy checksum plus the signature is sufficient to make
    // this a legacy RSDP candidate. Erasing its signature/checksum header
    // invalidates discovery without touching unrelated EBDA contents.
    ++Count;
    if (ZeroMatches) {
      for (I = 0; I < sizeof(Copy); ++I) Window[Offset + I] = 0;
    }
  }
  return Count;
}

STATIC EFI_STATUS ProtectOneLegacyRange(
  IN EFI_PHYSICAL_ADDRESS Base,
  IN UINT64 Length,
  IN CONST CHAR16 *Label,
  IN EFI_MEMORY_ATTRIBUTE_PROTOCOL *MemoryAttribute,
  IN EFI_CPU_ARCH_PROTOCOL *CpuArch
  )
{
  EFI_STATUS ProtocolStatus = EFI_UNSUPPORTED;
  EFI_STATUS PageTableStatus;
  UINTN ProtectedPages = 0, AlreadyAbsentPages = 0;

  if (MemoryAttribute != NULL) {
    ProtocolStatus = MemoryAttribute->SetMemoryAttributes(
      MemoryAttribute, Base, Length, EFI_MEMORY_RP);
  } else if (CpuArch != NULL && CpuArch->SetMemoryAttributes != NULL) {
    ProtocolStatus = CpuArch->SetMemoryAttributes(
      CpuArch, Base, Length, EFI_MEMORY_RP);
  }

  if (!EFI_ERROR(ProtocolStatus)) {
    Bar1LogPrint(L"LEGACY ACPI: %s EFI_MEMORY_RP request succeeded; auditing active page tables.\\n",
                 Label);
  } else {
    Bar1LogPrint(L"LEGACY ACPI: %s firmware RP interface returned %r; using local x86 page-table fallback.\\n",
                 Label, ProtocolStatus);
  }

  // This is both the fallback and the verification pass. If the firmware
  // protocol already cleared Present, these pages are counted as absent.
  // Otherwise we split large mappings as required and clear the 4-KiB PTE.
  PageTableStatus = LegacyProtectIdentityRange(
    Base, Length, &ProtectedPages, &AlreadyAbsentPages);
  if (EFI_ERROR(PageTableStatus)) {
    Bar1LogPrint(L"ERROR: %s local page-table protection failed: %r.\\n",
                 Label, PageTableStatus);
    return PageTableStatus;
  }

  Bar1LogPrint(L"LEGACY ACPI: %s protected=%u already-not-present=%u pages; protocol=%r.\\n",
               Label, (UINT32)ProtectedPages, (UINT32)AlreadyAbsentPages,
               ProtocolStatus);
  return EFI_SUCCESS;
}

STATIC EFI_STATUS ProtectLegacyAcpiDiscoveryMemory(VOID) {
  EFI_STATUS Status;
  EFI_MEMORY_ATTRIBUTE_PROTOCOL *MemoryAttribute = NULL;
  EFI_CPU_ARCH_PROTOCOL *CpuArch = NULL;
  EFI_PHYSICAL_ADDRESS EbdaBase, EbdaPage, EbdaScanPage;
  EFI_PHYSICAL_ADDRESS LegacyBase = 0xE0000;
  UINT64 EbdaScanLength;
  UINT16 EbdaSegment;
  UINTN EbdaCandidates = 0, BiosCandidates = 0;
  BOOLEAN EbdaMapped = FALSE, EbdaWritable = FALSE;\n  BOOLEAN BiosMapped = FALSE, BiosWritable = FALSE, BdaMapped = FALSE, BdaWritable = FALSE;

  Status = gBS->LocateProtocol(&gEfiMemoryAttributeProtocolGuid, NULL,
                               (VOID **)&MemoryAttribute);
  if (!EFI_ERROR(Status) && MemoryAttribute != NULL) {
    Bar1LogEvent(L"LEGACY ACPI PROTECT: Memory Attribute Protocol found");
  } else {
    MemoryAttribute = NULL;
    Status = gBS->LocateProtocol(&gEfiCpuArchProtocolGuid, NULL,
                                 (VOID **)&CpuArch);
    if (!EFI_ERROR(Status) && CpuArch != NULL &&
        CpuArch->SetMemoryAttributes != NULL) {
      Bar1LogEvent(L"LEGACY ACPI PROTECT: CPU Arch SetMemoryAttributes found");
    } else {
      CpuArch = NULL;
      Bar1LogEvent(L"LEGACY ACPI PROTECT: no firmware memory-attribute interface; local page-table path only");
    }
  }

  Status = LegacyInspectIdentityRange(0, EFI_PAGE_SIZE, &BdaMapped, &BdaWritable);
  if (EFI_ERROR(Status) || !BdaMapped) {
    Bar1LogPrint(L"ERROR: BIOS Data Area page 0000000000000000 is not identity-mapped; cannot safely obtain EBDA segment (%r).\\n",
                 Status);
    return EFI_UNSUPPORTED;
  }

  EbdaSegment = *(volatile UINT16 *)(UINTN)0x40E;
  if (EbdaSegment < 0x8000 || EbdaSegment >= 0xA000) {
    Bar1LogPrint(L"LEGACY ACPI: invalid EBDA segment 0x%04x; refusing guessed address.\\n",
                 EbdaSegment);
    return EFI_COMPROMISED_DATA;
  }
  EbdaBase = (EFI_PHYSICAL_ADDRESS)EbdaSegment << 4;
  EbdaPage = EbdaBase & ~(EFI_PAGE_SIZE - 1);
  EbdaScanPage = EbdaPage;
  EbdaScanLength = EFI_SIZE_TO_PAGES(
    (UINTN)(EbdaBase - EbdaScanPage) + 1024) * EFI_PAGE_SIZE;

  // Never dereference a legacy physical address until the active page tables
  // confirm that its identity mapping is present.
  Status = LegacyInspectIdentityRange(EbdaScanPage, EbdaScanLength, &EbdaMapped, &EbdaWritable);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"ERROR: cannot safely inspect EBDA identity mapping: %r.\\n", Status);
    return Status;
  }
  if (EbdaMapped) {
    EbdaCandidates = ScrubRsdpSignatures(EbdaBase, 1024, EbdaWritable);
    Bar1LogPrint(L"LEGACY ACPI: EBDA scan found %u valid RSDP candidate(s); writable signatures invalidated.\\n",
                 (UINT32)EbdaCandidates);
  } else {
    Bar1LogEvent(L"LEGACY ACPI: EBDA search page already absent/unmapped; scan skipped");
  }

  Status = LegacyInspectIdentityRange(LegacyBase, 0x20000, &BiosMapped, &BiosWritable);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"ERROR: cannot safely inspect BIOS-window identity mapping: %r.\\n", Status);
    return Status;
  }
  if (BiosMapped) {
    // Scan BEFORE applying RP. Reading the window after clearing Present
    // would itself trigger the page fault we are deliberately installing.
    BiosCandidates = ScrubRsdpSignatures(LegacyBase, 0x20000, FALSE);
    Bar1LogPrint(L"LEGACY ACPI: BIOS scan found %u valid RSDP candidate(s).\\n",
                 (UINT32)BiosCandidates);
  } else {
    Bar1LogEvent(L"LEGACY ACPI: BIOS search window already absent/unmapped; scan skipped");
  }

  Status = ProtectOneLegacyRange(
    EbdaPage, EbdaScanLength, L"EBDA search pages",
    MemoryAttribute, CpuArch);
  if (EFI_ERROR(Status)) return Status;

  Status = ProtectOneLegacyRange(
    LegacyBase, 0x20000, L"BIOS window E0000-FFFFF",
    MemoryAttribute, CpuArch);
  if (EFI_ERROR(Status)) {
    if (BiosCandidates != 0) {
      Bar1LogPrint(L"ERROR: BIOS window still contains %u valid RSDP candidate(s); refusing Windows launch.\\n",
                   (UINT32)BiosCandidates);
    }
    return Status;
  }

  Bar1LogPrint(L"LEGACY ACPI: EBDA candidates invalidated=%u; BIOS candidates observed=%u.\\n",
               (UINT32)EbdaCandidates, (UINT32)BiosCandidates);
  Bar1LogEvent(L"LEGACY ACPI: EBDA and BIOS legacy search mappings are not-present");
  return EFI_SUCCESS;
}

STATIC EFI_STATUS LaunchWindowsBootManager(IN EFI_HANDLE ImageHandle) {
  EFI_STATUS Status, LoadStatus;
  EFI_HANDLE *Handles = NULL;
  UINTN HandleCount = 0, Index;
  CONST CHAR16 *WindowsPath = L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi";
  EFI_HANDLE WindowsImage = NULL;
  EFI_DEVICE_PATH_PROTOCOL *DevicePath = NULL;

  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiSimpleFileSystemProtocolGuid,
                                   NULL, &HandleCount, &Handles);
  if (EFI_ERROR(Status) || Handles == NULL || HandleCount == 0) {
    Bar1LogPrint(L"ERROR: no Simple File System handles for Windows boot search: %r\n", Status);
    return EFI_NOT_FOUND;
  }
  Bar1LogPrint(L"WINDOWS: searching %u filesystem handles for %s\n",
               (UINT32)HandleCount, WindowsPath);
  LoadStatus = EFI_NOT_FOUND;
  for (Index = 0; Index < HandleCount; ++Index) {
    DevicePath = FileDevicePath(Handles[Index], WindowsPath);
    if (DevicePath == NULL) continue;
    Status = gBS->LoadImage(FALSE, ImageHandle, DevicePath, NULL, 0, &WindowsImage);
    FreePool(DevicePath);
    DevicePath = NULL;
    Bar1LogPrint(L"WINDOWS: filesystem %u LoadImage status=%r\n", (UINT32)Index, Status);
    if (!EFI_ERROR(Status)) {
      LoadStatus = EFI_SUCCESS;
      break;
    }
  }
  FreePool(Handles);
  if (EFI_ERROR(LoadStatus) || WindowsImage == NULL) {
    Bar1LogPrint(L"ERROR: Windows Boot Manager not found at %s on any filesystem.\n", WindowsPath);
    return EFI_NOT_FOUND;
  }
  Bar1LogEvent(L"WINDOWS: Windows Boot Manager image loaded");
  Status = ProtectLegacyAcpiDiscoveryMemory();
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"ERROR: legacy ACPI discovery memory could not be made read-protected; suppressing Windows launch.\n");
    gBS->UnloadImage(WindowsImage);
    return Status;
  }
  Bar1LogEvent(L"WINDOWS: legacy ACPI discovery memory read-protected; calling StartImage");
  Status = gBS->StartImage(WindowsImage, NULL, NULL);
  Bar1LogPrint(L"WARNING: Windows Boot Manager returned to EFI application: %r\n", Status);
  gBS->UnloadImage(WindowsImage);
  return Status;
}

EFI_STATUS EFIAPI UefiMain(IN EFI_HANDLE ImageHandle, IN EFI_SYSTEM_TABLE *SystemTable) {
  EFI_STATUS Status, AcpiStatus;
  (VOID)SystemTable;
  Status = Bar1LogInitialize(ImageHandle);
  if (EFI_ERROR(Status)) Print(L"WARNING: log initialization failed: %r\n", Status);
  else Bar1LogEvent(L"T7500 PCI map stage started");
  Print(L"T7500 RX 570 PCI map + ACPI handoff launcher\n");
  Print(L"Windows is NOT chainloaded by this application.\n");
  Status = RunAmdLinuxMapTransaction(ImageHandle);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"PCI transaction failed: %r\n", Status);
    Bar1LogStatus(L"AMD RX 570 transaction failed", Status);
    Bar1LogClose();
    return Status;
  }
  Bar1LogEvent(L"AMD PCI remap transaction passed");
  Bar1LogEvent(L"Closing parent log before ACPI child starts");
  Bar1LogClose();
  AcpiStatus = LaunchAcpiOverride(ImageHandle);
  Status = Bar1LogInitialize(ImageHandle);
  if (EFI_ERROR(Status)) {
    Print(L"WARNING: could not reopen parent log after ACPI child: %r\n", Status);
  }
  if (EFI_ERROR(AcpiStatus)) {
    Bar1LogPrint(L"ACPI handoff stage failed: %r\n", AcpiStatus);
    Bar1LogStatus(L"ACPI handoff failed; Windows boot suppressed", AcpiStatus);
    Bar1LogClose();
    return AcpiStatus;
  }
  Bar1LogEvent(L"ACPI handoff verified; starting Windows Boot Manager directly");
  Status = LaunchWindowsBootManager(ImageHandle);
  Bar1LogStatus(L"Windows Boot Manager StartImage returned", Status);
  Bar1LogClose();
  return Status;
}
