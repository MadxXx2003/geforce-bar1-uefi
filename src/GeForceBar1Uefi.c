// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  AMD RX 570 UEFI application entry point for the Clover environment.

  The HP ZBook 17 G6 runs the Windows UEFI boot path. Clover supplies the UEFI
  application environment. This application performs the PCI remap, reruns the global
  resource audit, and chainloads Windows Boot Manager only if the audit passes.
**/
#include <Uefi.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include "Bar1Log.h"
#include "WindowsBoot.h"

EFI_STATUS
EFIAPI
RunAmdRx570Transaction(IN EFI_HANDLE ImageHandle);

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

  Print(L"AMD RX 570 / HP ZBook 17 G6 / Root Port 7 / Clover path\n");
  Print(L"This build contains no NVIDIA BAR1/VSEC or USB-C/UCSI transaction.\n");

  Status = RunAmdRx570Transaction(ImageHandle);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD PCI remap transaction failed: %r\n", Status);
    Bar1LogStatus(L"AMD RX 570 transaction failed", Status);
  } else {
    Bar1LogEvent(L"AMD PCI remap and post-transaction resource audit passed");
    Bar1LogEvent(L"Starting Windows Boot Manager from UEFI BootOrder");
    Status = WindowsBootChainload(ImageHandle);
    if (EFI_ERROR(Status)) {
      Bar1LogStatus(L"Windows Boot Manager chainload failed or returned", Status);
    } else {
      Bar1LogEvent(L"Windows Boot Manager returned successfully");
    }
  }

  Bar1LogClose();
  return Status;
}
