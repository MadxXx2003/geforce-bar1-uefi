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
 * Deliberately deny reads from the legacy ACPI discovery windows before
 * transferring control to Windows. EFI_MEMORY_RP is a UEFI page-table
 * attribute; it is not a hardware lock and Windows may replace the page
 * tables after StartImage/ExitBootServices.
 */
STATIC EFI_STATUS ProtectLegacyAcpiDiscoveryMemory(VOID) {
  EFI_STATUS Status;
  EFI_MEMORY_ATTRIBUTE_PROTOCOL *MemoryAttribute = NULL;
  EFI_CPU_ARCH_PROTOCOL *CpuArch = NULL;
  EFI_PHYSICAL_ADDRESS EbdaPage;
  EFI_PHYSICAL_ADDRESS LegacyBase = 0xE0000;
  UINT64 Attributes = 0;
  UINT16 EbdaSegment;
  UINT64 EbdaBytes = EFI_PAGE_SIZE;
  UINT64 LegacyBytes = 0x20000;
  BOOLEAN CanVerify = FALSE;

  Status = gBS->LocateProtocol(&gEfiMemoryAttributeProtocolGuid, NULL,
                               (VOID **)&MemoryAttribute);
  if (!EFI_ERROR(Status) && MemoryAttribute != NULL) {
    CanVerify = TRUE;
    Bar1LogEvent(L"LEGACY ACPI PROTECT: using EFI_MEMORY_ATTRIBUTE_PROTOCOL");
  } else {
    // Clover and other EFI environments may expose the PI CPU architectural
    // protocol without installing the newer Memory Attribute Protocol.
    Status = gBS->LocateProtocol(&gEfiCpuArchProtocolGuid, NULL,
                                 (VOID **)&CpuArch);
    if (EFI_ERROR(Status) || CpuArch == NULL ||
        CpuArch->SetMemoryAttributes == NULL) {
      Bar1LogPrint(L"LEGACY ACPI PROTECT: neither Memory Attribute nor CPU Arch SetMemoryAttributes is available: %r\n",
                   Status);
      return EFI_UNSUPPORTED;
    }
    Bar1LogEvent(L"LEGACY ACPI PROTECT: using EFI_CPU_ARCH_PROTOCOL.SetMemoryAttributes");
  }

  // ACPI specifies that the RSDP may be in the first 1 KiB of the EBDA.
  EbdaSegment = *(volatile UINT16 *)(UINTN)0x40E;
  if (EbdaSegment < 0x8000 || EbdaSegment >= 0xA000) {
    Bar1LogPrint(L"LEGACY ACPI PROTECT: invalid EBDA segment 0x%04x; refusing guessed address.\n",
                 EbdaSegment);
    return EFI_COMPROMISED_DATA;
  }
  EbdaPage = ((EFI_PHYSICAL_ADDRESS)EbdaSegment << 4) & ~(EFI_PAGE_SIZE - 1);

  if (MemoryAttribute != NULL) {
    Status = MemoryAttribute->SetMemoryAttributes(MemoryAttribute, EbdaPage,
                                                   EbdaBytes, EFI_MEMORY_RP);
  } else {
    Status = CpuArch->SetMemoryAttributes(CpuArch, EbdaPage,
                                          EbdaBytes, EFI_MEMORY_RP);
  }
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"LEGACY ACPI PROTECT: EBDA page %016lx RP failed: %r\n",
                 EbdaPage, Status);
    return Status;
  }
  if (CanVerify) {
    Status = MemoryAttribute->GetMemoryAttributes(MemoryAttribute, EbdaPage,
                                                   EbdaBytes, &Attributes);
    if (EFI_ERROR(Status) || (Attributes & EFI_MEMORY_RP) == 0) {
      Bar1LogPrint(L"LEGACY ACPI PROTECT: EBDA RP verification failed: %r attrs=%016lx\n",
                   Status, Attributes);
      return EFI_SECURITY_VIOLATION;
    }
  }
  Bar1LogPrint(L"LEGACY ACPI PROTECT: EBDA RSDP scan page %016lx RP set%s.\n",
               EbdaPage, CanVerify ? L" and verified" : L" (CPU protocol success)");

  Attributes = 0;
  if (MemoryAttribute != NULL) {
    Status = MemoryAttribute->SetMemoryAttributes(MemoryAttribute, LegacyBase,
                                                   LegacyBytes, EFI_MEMORY_RP);
  } else {
    Status = CpuArch->SetMemoryAttributes(CpuArch, LegacyBase,
                                          LegacyBytes, EFI_MEMORY_RP);
  }
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"LEGACY ACPI PROTECT: E0000-FFFFF RP failed: %r\n", Status);
    return Status;
  }
  if (CanVerify) {
    Status = MemoryAttribute->GetMemoryAttributes(MemoryAttribute, LegacyBase,
                                                   LegacyBytes, &Attributes);
    if (EFI_ERROR(Status) || (Attributes & EFI_MEMORY_RP) == 0) {
      Bar1LogPrint(L"LEGACY ACPI PROTECT: E0000-FFFFF RP verification failed: %r attrs=%016lx\n",
                   Status, Attributes);
      return EFI_SECURITY_VIOLATION;
    }
  }
  Bar1LogPrint(L"LEGACY ACPI PROTECT: E0000-FFFFF RP set%s.\n",
               CanVerify ? L" and verified" : L" (CPU protocol success)");
  Bar1LogPrint(L"WARNING: Windows may replace EFI page tables; this is not a persistent physical-memory firewall.\n");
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
