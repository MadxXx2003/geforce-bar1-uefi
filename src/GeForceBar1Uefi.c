// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  AMD RX 570 UEFI application entry point for the Clover environment.

  The T7500 is a legacy-BIOS system. Clover supplies the UEFI application
  environment. This application performs the PCI remap and then returns to
  Clover so the operator can select the Linux boot entry for verification.
**/
#include <Uefi.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include "Bar1Log.h"

EFI_STATUS
EFIAPI
RunAmdRx570Transaction(IN EFI_HANDLE ImageHandle);

EFI_STATUS
EFIAPI
RunAmdLinuxMapTransaction(IN EFI_HANDLE ImageHandle);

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
    Bar1LogEvent(L"T7500 Linux PCI resource-map emulation started");
  }

  Print(L"T7500 Linux PCI resource-map emulation / Clover path\n");
  Print(L"This build contains no NVIDIA BAR1/VSEC or USB-C/UCSI transaction.\n");

  Status = RunAmdLinuxMapTransaction(ImageHandle);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD PCI remap transaction failed: %r\n", Status);
    Bar1LogStatus(L"AMD RX 570 transaction failed", Status);
  } else {
    Bar1LogEvent(L"AMD PCI remap transaction passed");
  }

  Bar1LogEvent(L"Returning to Clover; no operating-system chainload will be attempted");
  Bar1LogClose();
  return Status;
}
