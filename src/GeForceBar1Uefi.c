// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  AMD RX 570 UEFI application entry point for the Clover environment.

  This branch is intentionally independent of the NVIDIA implementation and
  DXE GCD services. The T7500 is a legacy-BIOS system; Clover supplies the
  UEFI application environment used to launch this image.
**/
#include <Uefi.h>
#include <Library/UefiLib.h>
#include "Bar1Log.h"

EFI_STATUS
EFIAPI
RunAmdRx570Transaction(IN EFI_HANDLE ImageHandle);

EFI_STATUS
EFIAPI
BootWindows(IN EFI_HANDLE ImageHandle);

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
    Bar1LogPrint(L"Windows chain-loading is intentionally skipped.\n");
    Bar1LogStatus(L"AMD RX 570 transaction failed", Status);
    Bar1LogClose();
    return Status;
  }

  Bar1LogPrint(L"AMD PCI remap transaction passed; chain-loading Windows.\n");
  Bar1LogEvent(L"AMD PCI remap transaction passed");
  Status = BootWindows(ImageHandle);
  Bar1LogStatus(L"BootWindows returned", Status);
  Bar1LogClose();
  return Status;
}
