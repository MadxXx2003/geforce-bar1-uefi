// SPDX-License-Identifier: GPL-3.0-or-later
/** T7500 PCI transaction followed by the separate ACPI handoff EFI. */
#include <Uefi.h>
#include <Protocol/LoadedImage.h>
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
  AcpiStatus = LaunchAcpiOverride(ImageHandle);
  if (EFI_ERROR(AcpiStatus)) {
    Bar1LogPrint(L"ACPI handoff stage failed: %r\n", AcpiStatus);
    Bar1LogStatus(L"ACPI handoff failed", AcpiStatus);
  } else Bar1LogEvent(L"ACPI handoff installed; returning to Clover");
  Bar1LogClose();
  return AcpiStatus;
}
