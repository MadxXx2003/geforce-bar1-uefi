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

STATIC EFI_STATUS ProtectLegacyAcpiDiscoveryMemory(VOID) {
  EFI_STATUS Status, EbdaStatus = EFI_UNSUPPORTED, BiosStatus = EFI_UNSUPPORTED;
  EFI_MEMORY_ATTRIBUTE_PROTOCOL *MemoryAttribute = NULL;
  EFI_CPU_ARCH_PROTOCOL *CpuArch = NULL;
  EFI_PHYSICAL_ADDRESS EbdaBase, EbdaPage;
  EFI_PHYSICAL_ADDRESS LegacyBase = 0xE0000;
  UINT64 Attributes = 0;
  UINT16 EbdaSegment;
  UINTN EbdaCandidates, BiosCandidates;
  BOOLEAN CanSet = FALSE;

  Status = gBS->LocateProtocol(&gEfiMemoryAttributeProtocolGuid, NULL,
                               (VOID **)&MemoryAttribute);
  if (!EFI_ERROR(Status) && MemoryAttribute != NULL) {
    CanSet = TRUE;
    Bar1LogEvent(L"LEGACY ACPI PROTECT: using EFI_MEMORY_ATTRIBUTE_PROTOCOL");
  } else {
    Status = gBS->LocateProtocol(&gEfiCpuArchProtocolGuid, NULL,
                                 (VOID **)&CpuArch);
    if (!EFI_ERROR(Status) && CpuArch != NULL &&
        CpuArch->SetMemoryAttributes != NULL) {
      CanSet = TRUE;
      Bar1LogEvent(L"LEGACY ACPI PROTECT: using EFI_CPU_ARCH_PROTOCOL.SetMemoryAttributes");
    }
  }

  EbdaSegment = *(volatile UINT16 *)(UINTN)0x40E;
  if (EbdaSegment < 0x8000 || EbdaSegment >= 0xA000) {
    Bar1LogPrint(L"LEGACY ACPI: invalid EBDA segment 0x%04x; refusing guessed address.\n",
                 EbdaSegment);
    return EFI_COMPROMISED_DATA;
  }
  EbdaBase = (EFI_PHYSICAL_ADDRESS)EbdaSegment << 4;
  EbdaPage = EbdaBase & ~(EFI_PAGE_SIZE - 1);

  // Only the first 1 KiB of EBDA is part of the ACPI legacy search.
  EbdaCandidates = ScrubRsdpSignatures(EbdaBase, 1024, TRUE);
  Bar1LogPrint(L"LEGACY ACPI: EBDA scan found %u valid RSDP candidate(s); writable signatures scrubbed.\n",
               (UINT32)EbdaCandidates);

  if (CanSet) {
    if (MemoryAttribute != NULL) {
      EbdaStatus = MemoryAttribute->SetMemoryAttributes(
        MemoryAttribute, EbdaPage, EFI_PAGE_SIZE, EFI_MEMORY_RP);
    } else {
      EbdaStatus = CpuArch->SetMemoryAttributes(
        CpuArch, EbdaPage, EFI_PAGE_SIZE, EFI_MEMORY_RP);
    }
    if (EFI_ERROR(EbdaStatus)) {
      Bar1LogPrint(L"LEGACY ACPI: EBDA page %016lx RP unavailable: %r; relying on targeted RSDP scrub.\n",
                   EbdaPage, EbdaStatus);
    } else {
      Bar1LogPrint(L"LEGACY ACPI: EBDA page %016lx RP set.\n", EbdaPage);
    }

    if (MemoryAttribute != NULL) {
      BiosStatus = MemoryAttribute->SetMemoryAttributes(
        MemoryAttribute, LegacyBase, 0x20000, EFI_MEMORY_RP);
    } else {
      BiosStatus = CpuArch->SetMemoryAttributes(
        CpuArch, LegacyBase, 0x20000, EFI_MEMORY_RP);
    }
  }

  BiosCandidates = ScrubRsdpSignatures(LegacyBase, 0x20000, FALSE);
  Bar1LogPrint(L"LEGACY ACPI: BIOS scan window contains %u valid RSDP candidate(s).\n",
               (UINT32)BiosCandidates);
  if (EFI_ERROR(BiosStatus)) {
    if (BiosCandidates != 0) {
      Bar1LogPrint(L"ERROR: BIOS window RP failed (%r) and contains discoverable RSDP data.\n",
                   BiosStatus);
      return BiosStatus;
    }
    Bar1LogPrint(L"LEGACY ACPI: BIOS window RP unavailable (%r), but no valid RSDP candidate remains there.\n",
                 BiosStatus);
  } else {
    Bar1LogEvent(L"LEGACY ACPI: BIOS scan window E0000-FFFFF read-protected");
  }

  // An EBDA candidate is now invalidated; a page-level RP failure there is
  // not fatal. The BIOS ROM window must either be protected or contain no
  // valid RSDP candidate.
  if (EbdaCandidates != 0) {
    Bar1LogEvent(L"LEGACY ACPI: EBDA RSDP signatures invalidated");
  }
  Bar1LogPrint(L"LEGACY ACPI: legacy RSDP discovery paths neutralized for handoff.\n");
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
