// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  Chainload the active Windows Boot Manager entry from UEFI BootOrder.

  The application only launches a Boot#### entry whose description contains
  "Windows Boot Manager". It does not change BootOrder, BootNext, or firmware
  variables. Secure Boot policy remains enforced by LoadImage().
**/
#include <Uefi.h>

#include <Guid/GlobalVariable.h>
#include <Protocol/DevicePath.h>

#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/UefiLib.h>

#include "WindowsBoot.h"
#include "Bar1Log.h"

#define LOAD_OPTION_ACTIVE  0x00000001U
#define LOAD_OPTION_HEADER_SIZE  6U

STATIC
BOOLEAN
DescriptionIsWindowsBootManager (
  IN CONST CHAR16 *Description,
  IN UINTN MaxChars
  )
{
  STATIC CONST CHAR16 Needle[] = L"Windows Boot Manager";
  UINTN I;
  UINTN J;
  CHAR16 A;
  CHAR16 B;

  if (Description == NULL) {
    return FALSE;
  }

  for (I = 0; I + (sizeof(Needle) / sizeof(Needle[0])) - 1 <= MaxChars; I++) {
    if (Description[I] == L'\0') {
      break;
    }

    for (J = 0; J < (sizeof(Needle) / sizeof(Needle[0])) - 1; J++) {
      A = Description[I + J];
      B = Needle[J];
      if (A >= L'a' && A <= L'z') {
        A = (CHAR16)(A - L'a' + L'A');
      }
      if (B >= L'a' && B <= L'z') {
        B = (CHAR16)(B - L'a' + L'A');
      }
      if (A != B) {
        break;
      }
    }

    if (J == (sizeof(Needle) / sizeof(Needle[0])) - 1) {
      return TRUE;
    }
  }

  return FALSE;
}

STATIC
EFI_STATUS
TryWindowsLoadOption (
  IN EFI_HANDLE ParentImageHandle,
  IN UINT16 BootNumber
  )
{
  EFI_STATUS Status;
  CHAR16 VariableName[9];
  UINTN DataSize;
  UINT32 Attributes;
  UINT8 *Data;
  UINT32 LoadAttributes;
  UINT16 FilePathListLength;
  UINTN DescriptionOffset;
  UINTN DescriptionChars;
  UINTN FilePathOffset;
  EFI_DEVICE_PATH_PROTOCOL *DevicePath;
  EFI_HANDLE ChildImage;
  UINTN ExitDataSize;
  CHAR16 *ExitData;

  Data = NULL;
  ChildImage = NULL;
  ExitData = NULL;
  ExitDataSize = 0;

  UnicodeSPrint(VariableName, sizeof(VariableName), L"Boot%04X", BootNumber);
  DataSize = 0;
  Status = gRT->GetVariable(
                  VariableName,
                  &gEfiGlobalVariableGuid,
                  &Attributes,
                  &DataSize,
                  NULL
                  );
  if (Status != EFI_BUFFER_TOO_SMALL || DataSize < LOAD_OPTION_HEADER_SIZE + sizeof(CHAR16)) {
    return EFI_NOT_FOUND;
  }

  Status = gBS->AllocatePool(EfiLoaderData, DataSize, (VOID **)&Data);
  if (EFI_ERROR(Status) || Data == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Status = gRT->GetVariable(
                  VariableName,
                  &gEfiGlobalVariableGuid,
                  &Attributes,
                  &DataSize,
                  Data
                  );
  if (EFI_ERROR(Status) || DataSize < LOAD_OPTION_HEADER_SIZE + sizeof(CHAR16)) {
    gBS->FreePool(Data);
    return EFI_NOT_FOUND;
  }

  CopyMem(&LoadAttributes, Data, sizeof(LoadAttributes));
  CopyMem(&FilePathListLength, Data + sizeof(UINT32), sizeof(FilePathListLength));
  if ((LoadAttributes & LOAD_OPTION_ACTIVE) == 0) {
    gBS->FreePool(Data);
    return EFI_NOT_FOUND;
  }

  DescriptionOffset = LOAD_OPTION_HEADER_SIZE;
  DescriptionChars = 0;
  while (DescriptionOffset + ((DescriptionChars + 1) * sizeof(CHAR16)) <= DataSize) {
    CHAR16 Ch;
    CopyMem(
      &Ch,
      Data + DescriptionOffset + (DescriptionChars * sizeof(CHAR16)),
      sizeof(CHAR16)
      );
    if (Ch == L'\0') {
      break;
    }
    DescriptionChars++;
  }

  if (DescriptionOffset + ((DescriptionChars + 1) * sizeof(CHAR16)) > DataSize) {
    gBS->FreePool(Data);
    return EFI_COMPROMISED_DATA;
  }

  if (!DescriptionIsWindowsBootManager(
         (CONST CHAR16 *)(Data + DescriptionOffset),
         DescriptionChars
         )) {
    gBS->FreePool(Data);
    return EFI_NOT_FOUND;
  }

  FilePathOffset = DescriptionOffset + ((DescriptionChars + 1) * sizeof(CHAR16));
  if (FilePathListLength < sizeof(EFI_DEVICE_PATH_PROTOCOL) ||
      FilePathOffset > DataSize ||
      FilePathListLength > DataSize - FilePathOffset) {
    Bar1LogPrint(L"Windows Boot Manager %s has an invalid device-path list.\n", VariableName);
    gBS->FreePool(Data);
    return EFI_COMPROMISED_DATA;
  }

  DevicePath = (EFI_DEVICE_PATH_PROTOCOL *)(Data + FilePathOffset);
  Bar1LogPrint(L"Trying UEFI entry %s (Windows Boot Manager).\n", VariableName);
  Status = gBS->LoadImage(
                  TRUE,
                  ParentImageHandle,
                  DevicePath,
                  NULL,
                  0,
                  &ChildImage
                  );
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"LoadImage(%s) failed: %r\n", VariableName, Status);
    gBS->FreePool(Data);
    return Status;
  }

  Status = gBS->StartImage(ChildImage, &ExitDataSize, &ExitData);
  if (ExitData != NULL) {
    Bar1LogPrint(L"Windows Boot Manager returned: %s\n", ExitData);
    gBS->FreePool(ExitData);
  } else {
    Bar1LogPrint(L"Windows Boot Manager returned: %r\n", Status);
  }

  gBS->UnloadImage(ChildImage);
  gBS->FreePool(Data);
  return Status;
}

EFI_STATUS
EFIAPI
WindowsBootChainload (
  IN EFI_HANDLE ParentImageHandle
  )
{
  EFI_STATUS Status;
  UINT16 *BootOrder;
  UINTN BootOrderSize;
  UINTN Count;
  UINTN I;
  EFI_STATUS LastStatus;

  BootOrder = NULL;
  BootOrderSize = 0;
  LastStatus = EFI_NOT_FOUND;

  Status = gRT->GetVariable(
                  L"BootOrder",
                  &gEfiGlobalVariableGuid,
                  NULL,
                  &BootOrderSize,
                  NULL
                  );
  if (Status != EFI_BUFFER_TOO_SMALL || BootOrderSize < sizeof(UINT16) ||
      (BootOrderSize % sizeof(UINT16)) != 0) {
    Bar1LogPrint(L"Windows chainload unavailable: UEFI BootOrder could not be read (%r).\n", Status);
    return EFI_NOT_FOUND;
  }

  Status = gBS->AllocatePool(EfiLoaderData, BootOrderSize, (VOID **)&BootOrder);
  if (EFI_ERROR(Status) || BootOrder == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Status = gRT->GetVariable(
                  L"BootOrder",
                  &gEfiGlobalVariableGuid,
                  NULL,
                  &BootOrderSize,
                  BootOrder
                  );
  if (EFI_ERROR(Status)) {
    gBS->FreePool(BootOrder);
    Bar1LogPrint(L"Windows chainload unavailable: BootOrder read failed (%r).\n", Status);
    return Status;
  }

  Count = BootOrderSize / sizeof(UINT16);
  Bar1LogPrint(L"Post-audit passed. Searching %u UEFI BootOrder entries for Windows Boot Manager.\n", Count);

  for (I = 0; I < Count; I++) {
    Status = TryWindowsLoadOption(ParentImageHandle, BootOrder[I]);
    if (Status == EFI_NOT_FOUND) {
      continue;
    }

    LastStatus = Status;
    if (!EFI_ERROR(Status)) {
      break;
    }
  }

  gBS->FreePool(BootOrder);

  if (LastStatus == EFI_NOT_FOUND) {
    Bar1LogPrint(L"No active Windows Boot Manager entry was found in UEFI BootOrder.\n");
  }

  return LastStatus;
}
