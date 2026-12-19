// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  T7500 ACPI root-table handoff stage.

  This first implementation creates a private RSDP + XSDT while preserving
  the firmware's existing ACPI table payloads. It is deliberately an audit
  scaffold: it does NOT rewrite DSDT/PCI0._CRS yet. The replacement root
  remains installed after this application returns to Clover.
**/
#include <Uefi.h>
#include <Guid/Acpi.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>

#define ACPI_SIG_RSDP SIGNATURE_64('R','S','D',' ','P','T','R',' ')
#define ACPI_SIG_XSDT SIGNATURE_32('X','S','D','T')
#define ACPI_MAX_TABLES 256
#define ACPI_MAX_XSDT_LENGTH (sizeof(EFI_ACPI_DESCRIPTION_HEADER) + ACPI_MAX_TABLES * sizeof(UINT64))

#pragma pack(1)
typedef struct {
  UINT64 Signature;
  UINT8 Checksum;
  CHAR8 OemId[6];
  UINT8 Revision;
  UINT32 RsdtAddress;
  UINT32 Length;
  UINT64 XsdtAddress;
  UINT8 ExtendedChecksum;
  UINT8 Reserved[3];
} T7500_RSDP;

typedef struct {
  UINT32 Signature;
  UINT32 Length;
  UINT8 Revision;
  UINT8 Checksum;
  CHAR8 OemId[6];
  CHAR8 OemTableId[8];
  UINT32 OemRevision;
  UINT32 CreatorId;
  UINT32 CreatorRevision;
} EFI_ACPI_DESCRIPTION_HEADER;
#pragma pack()

STATIC UINT8
Checksum8(CONST VOID *Buffer, UINTN Length)
{
  CONST UINT8 *P = (CONST UINT8 *)Buffer;
  UINT8 Sum = 0;
  UINTN I;
  for (I = 0; I < Length; ++I) Sum = (UINT8)(Sum + P[I]);
  return (UINT8)(0U - Sum);
}

STATIC BOOLEAN
ChecksumValid(CONST VOID *Buffer, UINTN Length)
{
  CONST UINT8 *P = (CONST UINT8 *)Buffer;
  UINT8 Sum = 0;
  UINTN I;
  for (I = 0; I < Length; ++I) Sum = (UINT8)(Sum + P[I]);
  return Sum == 0;
}

STATIC T7500_RSDP *
FindRsdp(VOID)
{
  UINTN I;
  for (I = 0; I < gST->NumberOfTableEntries; ++I) {
    EFI_CONFIGURATION_TABLE *Entry = &gST->ConfigurationTable[I];
    if (CompareGuid(&Entry->VendorGuid, &gEfiAcpi20TableGuid) ||
        CompareGuid(&Entry->VendorGuid, &gEfiAcpiTableGuid)) {
      T7500_RSDP *R = (T7500_RSDP *)Entry->VendorTable;
      if (R != NULL && R->Signature == ACPI_SIG_RSDP &&
          ChecksumValid(R, 20) && R->Revision >= 2 &&
          R->Length >= sizeof(T7500_RSDP) &&
          ChecksumValid(R, sizeof(T7500_RSDP))) {
        return R;
      }
    }
  }
  return NULL;
}

STATIC EFI_STATUS
InstallPrivateRoot(VOID)
{
  T7500_RSDP *OldRsdp, *NewRsdp;
  EFI_ACPI_DESCRIPTION_HEADER *OldXsdt, *NewXsdt;
  UINT64 *OldEntries, *NewEntries;
  EFI_PHYSICAL_ADDRESS Allocation;
  UINTN EntryCount, XsdtLength, TotalBytes, Pages, I;
  UINT8 *Base;
  EFI_STATUS Status;
  UINTN FadtCount = 0, DsdtCount = 0;

  OldRsdp = FindRsdp();
  if (OldRsdp == NULL) {
    Print(L"ERROR: No valid ACPI 2.0+ RSDP found in EFI configuration tables.\n");
    return EFI_NOT_FOUND;
  }

  OldXsdt = (EFI_ACPI_DESCRIPTION_HEADER *)(UINTN)OldRsdp->XsdtAddress;
  if (OldXsdt == NULL || OldXsdt->Signature != ACPI_SIG_XSDT ||
      OldXsdt->Length < sizeof(EFI_ACPI_DESCRIPTION_HEADER) ||
      OldXsdt->Length > ACPI_MAX_XSDT_LENGTH ||
      ((OldXsdt->Length - sizeof(EFI_ACPI_DESCRIPTION_HEADER)) % sizeof(UINT64)) != 0 ||
      !ChecksumValid(OldXsdt, OldXsdt->Length)) {
    Print(L"ERROR: Original XSDT is malformed or checksum-invalid.\n");
    return EFI_COMPROMISED_DATA;
  }

  EntryCount = (OldXsdt->Length - sizeof(EFI_ACPI_DESCRIPTION_HEADER)) / sizeof(UINT64);
  if (EntryCount == 0 || EntryCount > ACPI_MAX_TABLES) return EFI_COMPROMISED_DATA;
  XsdtLength = sizeof(EFI_ACPI_DESCRIPTION_HEADER) + EntryCount * sizeof(UINT64);
  TotalBytes = sizeof(T7500_RSDP) + 15 + XsdtLength;
  Pages = EFI_SIZE_TO_PAGES(TotalBytes);
  Allocation = 0;
  Status = gBS->AllocatePages(AllocateAnyPages, EfiACPIReclaimMemory, Pages, &Allocation);
  if (EFI_ERROR(Status)) {
    Print(L"ERROR: ACPI reclaim-memory allocation failed: %r\n", Status);
    return Status;
  }

  Base = (UINT8 *)(UINTN)Allocation;
  ZeroMem(Base, EFI_PAGES_TO_SIZE(Pages));
  NewRsdp = (T7500_RSDP *)Base;
  NewXsdt = (EFI_ACPI_DESCRIPTION_HEADER *)(UINTN)ALIGN_VALUE(
      (UINTN)(Base + sizeof(T7500_RSDP)), 16);
  OldEntries = (UINT64 *)((UINT8 *)OldXsdt + sizeof(EFI_ACPI_DESCRIPTION_HEADER));
  NewEntries = (UINT64 *)((UINT8 *)NewXsdt + sizeof(EFI_ACPI_DESCRIPTION_HEADER));

  CopyMem(NewXsdt, OldXsdt, sizeof(EFI_ACPI_DESCRIPTION_HEADER));
  NewXsdt->Signature = ACPI_SIG_XSDT;
  NewXsdt->Length = (UINT32)XsdtLength;
  NewXsdt->Checksum = 0;
  for (I = 0; I < EntryCount; ++I) {
    EFI_ACPI_DESCRIPTION_HEADER *Table =
      (EFI_ACPI_DESCRIPTION_HEADER *)(UINTN)OldEntries[I];
    if (Table == NULL || Table->Length < sizeof(EFI_ACPI_DESCRIPTION_HEADER)) {
      gBS->FreePages(Allocation, Pages);
      return EFI_COMPROMISED_DATA;
    }
    NewEntries[I] = OldEntries[I];
    if (Table->Signature == SIGNATURE_32('F','A','C','P')) ++FadtCount;
    if (Table->Signature == SIGNATURE_32('D','S','D','T')) ++DsdtCount;
    Print(L"ACPI[%03u] sig=%c%c%c%c len=%u addr=%016lx\n",
      (UINT32)I,
      (CHAR16)(Table->Signature & 0xFF),
      (CHAR16)((Table->Signature >> 8) & 0xFF),
      (CHAR16)((Table->Signature >> 16) & 0xFF),
      (CHAR16)((Table->Signature >> 24) & 0xFF),
      Table->Length, OldEntries[I]);
  }
  NewXsdt->Checksum = Checksum8(NewXsdt, XsdtLength);

  CopyMem(NewRsdp, OldRsdp, sizeof(T7500_RSDP));
  NewRsdp->Signature = ACPI_SIG_RSDP;
  NewRsdp->Revision = 2;
  NewRsdp->Length = sizeof(T7500_RSDP);
  NewRsdp->XsdtAddress = (UINT64)(UINTN)NewXsdt;
  NewRsdp->Checksum = 0;
  NewRsdp->ExtendedChecksum = 0;
  NewRsdp->Checksum = Checksum8(NewRsdp, 20);
  NewRsdp->ExtendedChecksum = Checksum8(NewRsdp, sizeof(T7500_RSDP));

  Print(L"Original RSDP=%p XSDT=%p entries=%u\n", OldRsdp, OldXsdt, (UINT32)EntryCount);
  Print(L"Private RSDP=%p XSDT=%p XSDT length=%u\n", NewRsdp, NewXsdt, (UINT32)XsdtLength);
  Print(L"FADT entries=%u DSDT entries=%u\n", (UINT32)FadtCount, (UINT32)DsdtCount);
  Print(L"NOTE: Table payloads are still firmware originals; PCI0._CRS is NOT changed in this stage.\n");

  Status = gBS->InstallConfigurationTable(&gEfiAcpi20TableGuid, NewRsdp);
  if (EFI_ERROR(Status)) {
    gBS->FreePages(Allocation, Pages);
    return Status;
  }
  Status = gBS->InstallConfigurationTable(&gEfiAcpiTableGuid, NewRsdp);
  if (EFI_ERROR(Status)) {
    Print(L"WARNING: ACPI 2.0 root installed but ACPI 1.0 alias update failed: %r\n", Status);
    return Status;
  }

  Print(L"PASS: Private ACPI RSDP/XSDT installed. Allocation retained as ACPI reclaim memory.\n");
  Print(L"Return to Clover and boot Windows only after reviewing the ACPI audit.\n");
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
UefiMain(IN EFI_HANDLE ImageHandle, IN EFI_SYSTEM_TABLE *SystemTable)
{
  (VOID)ImageHandle;
  (VOID)SystemTable;
  Print(L"\n=== T7500 ACPI ROOT HANDOFF ===\n");
  Print(L"This is stage 1: private ACPI root, original table payloads preserved.\n");
  return InstallPrivateRoot();
}
