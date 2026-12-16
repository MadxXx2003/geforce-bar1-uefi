// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  AMD RX 570 UEFI application entry point for the Clover environment.

  This branch is intentionally independent of the NVIDIA implementation and
  DXE GCD services. The T7500 is a legacy-BIOS system; Clover supplies the
  UEFI application environment used to launch this image.
**/
#include <Uefi.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Protocol/LoadedImage.h>
#include "Bar1Log.h"

EFI_STATUS
EFIAPI
RunAmdRx570Transaction(IN EFI_HANDLE ImageHandle);


STATIC
EFI_STATUS
LaunchCloverAgain(IN EFI_HANDLE ParentImageHandle)
{
  EFI_STATUS Status;
  EFI_LOADED_IMAGE_PROTOCOL *LoadedImage;
  EFI_DEVICE_PATH_PROTOCOL *CloverPath;
  EFI_HANDLE CloverImage;
  UINTN ExitDataSize;
  CHAR16 *ExitData;

  LoadedImage = NULL;
  CloverPath = NULL;
  CloverImage = NULL;
  ExitDataSize = 0;
  ExitData = NULL;

  Status = gBS->HandleProtocol(ParentImageHandle,
                               &gEfiLoadedImageProtocolGuid,
                               (VOID **)&LoadedImage);
  if (EFI_ERROR(Status) || LoadedImage == NULL ||
      LoadedImage->DeviceHandle == NULL) {
    Bar1LogPrint(L"Clover relaunch: cannot identify the volume our EFI app was loaded from: %r\n",
                 Status);
    return EFI_ERROR(Status) ? Status : EFI_NOT_FOUND;
  }

  // Resolve the Clover executable on the same filesystem volume as this app.
  // On the current setup this is FS0:\\EFI\\BOOT\\BOOTX64.EFI.
  CloverPath = FileDevicePath(LoadedImage->DeviceHandle,
                              L"\\EFI\\BOOT\\BOOTX64.EFI");
  if (CloverPath == NULL) {
    Bar1LogPrint(L"Clover relaunch: could not construct the bootx64.efi device path.\n");
    return EFI_OUT_OF_RESOURCES;
  }

  Bar1LogPrint(L"Clover relaunch: LoadImage(\\EFI\\BOOT\\BOOTX64.EFI) starting.\n");
  Status = gBS->LoadImage(FALSE, ParentImageHandle, CloverPath,
                          NULL, 0, &CloverImage);
  FreePool(CloverPath);
  Bar1LogStatus(L"Clover relaunch: LoadImage", Status);
  if (EFI_ERROR(Status)) return Status;

  Bar1LogPrint(L"Clover relaunch: starting child Clover image; watch its exception/output.\n");
  Status = gBS->StartImage(CloverImage, &ExitDataSize, &ExitData);
  Bar1LogStatus(L"Clover relaunch: StartImage returned", Status);

  if (ExitData != NULL && ExitDataSize >= sizeof(CHAR16)) {
    ExitData[(ExitDataSize / sizeof(CHAR16)) - 1] = L'\0';
    Bar1LogPrint(L"Clover relaunch exit data: %s\n", ExitData);
    FreePool(ExitData);
  } else if (ExitData != NULL) {
    FreePool(ExitData);
  }

  {
    EFI_STATUS UnloadStatus = gBS->UnloadImage(CloverImage);
    Bar1LogStatus(L"Clover relaunch: UnloadImage", UnloadStatus);
  }

  return Status;
}

EFI_STATUS
EFIAPI
UefiMain(
  IN EFI_HANDLE ImageHandle,
  IN EFI_SYSTEM_TABLE *SystemTable
  )
{
  EFI_STATUS Status;

  (VOID)SystemTable;
  Status = Bar1LogInitialize(ImageHandle);
  if (EFI_ERROR(Status)) {
    Print(L"WARNING: Could not initialize log file: %r\n", Status);
  } else {
    Bar1LogEvent(L"AMD RX 570 Clover UEFI application started");
  }

  Print(L"AMD RX 570 / Dell Precision T7500 / Clover path\n");
  Print(L"This build contains no NVIDIA BAR1/VSEC or USB-C/UCSI transaction.\n");

  Status = RunAmdRx570Transaction(ImageHandle);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD PCI remap transaction failed: %r\n", Status);
    Bar1LogPrint(L"Windows chain-loading is disabled; returning to Clover.\n");
    Bar1LogStatus(L"AMD RX 570 transaction failed", Status);
  } else {
    Bar1LogPrint(L"AMD PCI remap transaction passed. Windows chain-loading is disabled; returning to Clover.\n");
    Bar1LogEvent(L"AMD PCI remap transaction passed; Windows chain-loading disabled");
  }

  if (!EFI_ERROR(Status)) {
    EFI_STATUS CloverStatus;

    // Deliberately start a fresh Clover image from our EFI application so
    // Clover's own GOP reinitialization path (and any exception it reports)
    // becomes observable after the PCI BAR/window remap.
    CloverStatus = LaunchCloverAgain(ImageHandle);
    if (EFI_ERROR(CloverStatus)) {
      Bar1LogPrint(L"Clover relaunch returned an error: %r\n", CloverStatus);
    }
  }

  Bar1LogClose();
  return Status;
}
