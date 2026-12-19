// SPDX-License-Identifier: GPL-3.0-or-later
/** T7500 ACPI handoff launcher with legacy ACPI shadow mapping. */
#include <Uefi.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include "Bar1Log.h"
#include "LegacyPageProtect.h"
#include "LegacyAcpiShadow.h"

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
  Status = LegacyAcpiShadowInstall();
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"ERROR: legacy ACPI shadow could not be installed; suppressing Windows launch.\n");
    gBS->UnloadImage(WindowsImage);
    return Status;
  }
  Bar1LogEvent(L"WINDOWS: legacy ACPI shadow active; calling StartImage");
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
  else Bar1LogEvent(L"T7500 ACPI handoff launcher started; RX 570 PCI transaction ENABLED");
  Print(L"T7500 ACPI handoff launcher (RX 570 PCI transaction ENABLED)\n");
  Print(L"Installing the Root Port 3 ACPI override before the RX 570 PCI transaction.\n");
  Bar1LogEvent(L"ACPI override and Root Port 3 RX 570 transaction are enabled");
  Bar1LogEvent(L"Closing parent log before ACPI child starts");
  Bar1LogClose();

  AcpiStatus = LaunchAcpiOverride(ImageHandle);
  Status = Bar1LogInitialize(ImageHandle);
  if (EFI_ERROR(Status)) {
    Print(L"WARNING: could not reopen parent log after ACPI child: %r\n", Status);
  }
  if (EFI_ERROR(AcpiStatus)) {
    Bar1LogPrint(L"ACPI handoff stage failed: %r\n", AcpiStatus);
    Bar1LogStatus(L"ACPI handoff failed; PCI transaction and Windows boot suppressed", AcpiStatus);
    Bar1LogClose();
    return AcpiStatus;
  }

  Bar1LogEvent(L"ACPI handoff succeeded; enabling Root Port 3 RX 570 Linux-map transaction");
  Bar1LogEvent(L"Disabling GOP console output before BAR0 relocation; diagnostics remain file-logged");
  Bar1LogDisableConsole();
  Status = RunAmdLinuxMapTransaction(ImageHandle);
  if (EFI_ERROR(Status)) {
    Bar1LogStatus(L"RX 570 PCI transaction failed; Windows boot suppressed", Status);
    Bar1LogClose();
    return Status;
  }
  Bar1LogEvent(L"RX 570 PCI transaction passed read-back verification; proceeding to Windows");

  Status = LaunchWindowsBootManager(ImageHandle);
  Bar1LogStatus(L"Windows Boot Manager StartImage returned", Status);
  Bar1LogClose();
  return Status;
}
