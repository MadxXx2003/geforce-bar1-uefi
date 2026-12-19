// SPDX-License-Identifier: GPL-3.0-or-later
/** Install the embedded Root Port 3 DSDT through a private ACPI root.
  Original firmware tables are left untouched; only the advertised RSDP changes.
**/
#include <Uefi.h>
#include <Guid/Acpi.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>
#include "T7500DsdtAml.h"

#define ACPI_SIG_RSDP SIGNATURE_64('R','S','D',' ','P','T','R',' ')
#define ACPI_SIG_XSDT SIGNATURE_32('X','S','D','T')
#define ACPI_SIG_RSDT SIGNATURE_32('R','S','D','T')
#define ACPI_SIG_FADT SIGNATURE_32('F','A','C','P')
#define ACPI_SIG_DSDT SIGNATURE_32('D','S','D','T')
#define ACPI_MAX_TABLES 256
#define FADT_DSDT_OFFSET 40
#define FADT_X_DSDT_OFFSET 140
#define FADT_MIN_LENGTH 148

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
} T7500_ACPI_HEADER;
#pragma pack()

STATIC UINT8 Checksum8(CONST VOID *Buffer, UINTN Length) {
  CONST UINT8 *P = (CONST UINT8 *)Buffer;
  UINT8 Sum = 0;
  UINTN I;
  for (I = 0; I < Length; ++I) Sum = (UINT8)(Sum + P[I]);
  return (UINT8)(0U - Sum);
}
STATIC BOOLEAN ChecksumValid(CONST VOID *Buffer, UINTN Length) {
  CONST UINT8 *P = (CONST UINT8 *)Buffer;
  UINT8 Sum = 0;
  UINTN I;
  for (I = 0; I < Length; ++I) Sum = (UINT8)(Sum + P[I]);
  return Sum == 0;
}
STATIC T7500_RSDP *FindRsdp(VOID) {
  UINTN I;
  for (I = 0; I < gST->NumberOfTableEntries; ++I) {
    EFI_CONFIGURATION_TABLE *Entry = &gST->ConfigurationTable[I];
    if (CompareGuid(&Entry->VendorGuid, &gEfiAcpi20TableGuid) ||
        CompareGuid(&Entry->VendorGuid, &gEfiAcpiTableGuid)) {
      T7500_RSDP *R = (T7500_RSDP *)Entry->VendorTable;
      if (R != NULL && R->Signature == ACPI_SIG_RSDP &&
          ChecksumValid(R, 20) && R->Revision >= 2 &&
          R->Length >= sizeof(T7500_RSDP) &&
          ChecksumValid(R, sizeof(T7500_RSDP))) return R;
    }
  }
  return NULL;
}

STATIC EFI_STATUS InstallPrivateRoot(VOID) {
  T7500_RSDP *OldRsdp, *NewRsdp;
  T7500_ACPI_HEADER *OldXsdt, *NewXsdt, *OldRsdt, *NewRsdt;
  T7500_ACPI_HEADER *OldFadt, *NewFadt, *NewDsdt;
  UINT64 *OldEntries, *NewEntries;
  UINT32 *OldRsdtEntries, *NewRsdtEntries;
  EFI_PHYSICAL_ADDRESS Allocation = 0, MaxAddress = 0xFFFFFFFFULL;
  UINTN EntryCount, XsdtLength, RsdtCount, RsdtLength;
  UINTN FadtLength, DsdtLength, TotalBytes, Pages;
  UINTN RsdpOffset, XsdtOffset, RsdtOffset, FadtOffset, DsdtOffset;
  UINTN I, FadtIndex = MAX_UINTN, RsdtFadtIndex = MAX_UINTN;
  UINT8 *Base;
  EFI_STATUS Status;
  UINTN FadtCount = 0, RsdtFadtCount = 0;
  UINT64 OldDsdtAddress = 0;
  UINT32 Dsdt32;
  UINT64 Dsdt64;

  DsdtLength = (UINTN)gT7500DsdtAml_len;
  if (DsdtLength < sizeof(T7500_ACPI_HEADER)) {
    Print(L"ERROR: embedded DSDT is too small.\n");
    return EFI_COMPROMISED_DATA;
  }
  NewDsdt = (T7500_ACPI_HEADER *)(UINTN)gT7500DsdtAml;
  if (NewDsdt->Signature != ACPI_SIG_DSDT ||
      NewDsdt->Length != DsdtLength ||
      !ChecksumValid(gT7500DsdtAml, DsdtLength)) {
    Print(L"ERROR: embedded AML is not a valid checksummed DSDT.\n");
    return EFI_COMPROMISED_DATA;
  }

  OldRsdp = FindRsdp();
  if (OldRsdp == NULL) {
    Print(L"ERROR: No valid ACPI 2.0+ RSDP in EFI configuration tables.\n");
    return EFI_NOT_FOUND;
  }
  OldXsdt = (T7500_ACPI_HEADER *)(UINTN)OldRsdp->XsdtAddress;
  if (OldXsdt == NULL || OldXsdt->Signature != ACPI_SIG_XSDT ||
      OldXsdt->Length < sizeof(T7500_ACPI_HEADER) ||
      OldXsdt->Length > sizeof(T7500_ACPI_HEADER) + ACPI_MAX_TABLES * sizeof(UINT64) ||
      ((OldXsdt->Length - sizeof(T7500_ACPI_HEADER)) % sizeof(UINT64)) != 0 ||
      !ChecksumValid(OldXsdt, OldXsdt->Length)) {
    Print(L"ERROR: Original XSDT malformed or checksum-invalid.\n");
    return EFI_COMPROMISED_DATA;
  }
  OldRsdt = (T7500_ACPI_HEADER *)(UINTN)OldRsdp->RsdtAddress;
  if (OldRsdt == NULL || OldRsdt->Signature != ACPI_SIG_RSDT ||
      OldRsdt->Length < sizeof(T7500_ACPI_HEADER) ||
      OldRsdt->Length > sizeof(T7500_ACPI_HEADER) + ACPI_MAX_TABLES * sizeof(UINT32) ||
      ((OldRsdt->Length - sizeof(T7500_ACPI_HEADER)) % sizeof(UINT32)) != 0 ||
      !ChecksumValid(OldRsdt, OldRsdt->Length)) {
    Print(L"ERROR: Original RSDT malformed or checksum-invalid.\\n");
    return EFI_COMPROMISED_DATA;
  }
  RsdtCount = (OldRsdt->Length - sizeof(T7500_ACPI_HEADER)) / sizeof(UINT32);
  if (RsdtCount == 0 || RsdtCount > ACPI_MAX_TABLES) return EFI_COMPROMISED_DATA;
  OldRsdtEntries = (UINT32 *)((UINT8 *)OldRsdt + sizeof(T7500_ACPI_HEADER));
  for (I = 0; I < RsdtCount; ++I) {
    T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldRsdtEntries[I];
    if (Table == NULL || Table->Length < sizeof(T7500_ACPI_HEADER))
      return EFI_COMPROMISED_DATA;
    if (Table->Signature == ACPI_SIG_FADT) {
      RsdtFadtIndex = I;
      ++RsdtFadtCount;
    }
  }
  if (RsdtFadtCount != 1 || RsdtFadtIndex == MAX_UINTN) {
    Print(L"ERROR: expected exactly one FADT in RSDT; found %u.\\n",
          (UINT32)RsdtFadtCount);
    return EFI_COMPROMISED_DATA;
  }

  EntryCount = (OldXsdt->Length - sizeof(T7500_ACPI_HEADER)) / sizeof(UINT64);
  if (EntryCount == 0 || EntryCount > ACPI_MAX_TABLES) return EFI_COMPROMISED_DATA;
  OldEntries = (UINT64 *)((UINT8 *)OldXsdt + sizeof(T7500_ACPI_HEADER));

  for (I = 0; I < EntryCount; ++I) {
    T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldEntries[I];
    if (Table == NULL || Table->Length < sizeof(T7500_ACPI_HEADER)) {
      return EFI_COMPROMISED_DATA;
    }
    if (Table->Signature == ACPI_SIG_FADT) {
      OldFadt = Table;
      FadtIndex = I;
      ++FadtCount;
    }
  }
  if (FadtCount != 1 || FadtIndex == MAX_UINTN) {
    Print(L"ERROR: expected exactly one FADT in XSDT; found %u.\n", (UINT32)FadtCount);
    return EFI_COMPROMISED_DATA;
  }
  OldFadt = (T7500_ACPI_HEADER *)(UINTN)OldEntries[FadtIndex];
  FadtLength = OldFadt->Length;
  if (FadtLength < FADT_MIN_LENGTH || FadtLength > 4096) {
    Print(L"ERROR: FADT length %u cannot safely update both DSDT pointers.\n",
          (UINT32)FadtLength);
    return EFI_UNSUPPORTED;
  }
  CopyMem(&Dsdt32, (UINT8 *)OldFadt + FADT_DSDT_OFFSET, sizeof(Dsdt32));
  CopyMem(&Dsdt64, (UINT8 *)OldFadt + FADT_X_DSDT_OFFSET, sizeof(Dsdt64));
  OldDsdtAddress = (Dsdt64 != 0) ? Dsdt64 : Dsdt32;
  if (OldDsdtAddress == 0) {
    Print(L"ERROR: firmware FADT has no DSDT pointer.\n");
    return EFI_COMPROMISED_DATA;
  }

  XsdtLength = sizeof(T7500_ACPI_HEADER) + EntryCount * sizeof(UINT64);
  RsdpOffset = 0;
  XsdtOffset = ALIGN_VALUE(sizeof(T7500_RSDP), 16);
  RsdtLength = sizeof(T7500_ACPI_HEADER) + RsdtCount * sizeof(UINT32);
  RsdtOffset = ALIGN_VALUE(XsdtOffset + XsdtLength, 16);
  FadtOffset = ALIGN_VALUE(RsdtOffset + RsdtLength, 16);
  DsdtOffset = ALIGN_VALUE(FadtOffset + FadtLength, 16);
  TotalBytes = DsdtOffset + DsdtLength;
  Pages = EFI_SIZE_TO_PAGES(TotalBytes);

  // Keep the DSDT below 4 GiB so both legacy FADT.DSDT and X_DSDT can agree.
  Status = gBS->AllocatePages(AllocateMaxAddress, EfiACPIReclaimMemory,
                              Pages, &MaxAddress);
  if (EFI_ERROR(Status)) {
    Print(L"ERROR: cannot allocate ACPI reclaim pages below 4 GiB: %r\n", Status);
    return Status;
  }
  Allocation = MaxAddress;
  Base = (UINT8 *)(UINTN)Allocation;
  ZeroMem(Base, EFI_PAGES_TO_SIZE(Pages));
  NewRsdp = (T7500_RSDP *)(Base + RsdpOffset);
  NewXsdt = (T7500_ACPI_HEADER *)(Base + XsdtOffset);
  NewRsdt = (T7500_ACPI_HEADER *)(Base + RsdtOffset);
  NewFadt = (T7500_ACPI_HEADER *)(Base + FadtOffset);
  NewDsdt = (T7500_ACPI_HEADER *)(Base + DsdtOffset);

  CopyMem(NewDsdt, gT7500DsdtAml, DsdtLength);
  CopyMem(NewFadt, OldFadt, FadtLength);
  CopyMem(NewXsdt, OldXsdt, sizeof(T7500_ACPI_HEADER));
  NewXsdt->Length = (UINT32)XsdtLength;
  NewXsdt->Checksum = 0;
  NewEntries = (UINT64 *)((UINT8 *)NewXsdt + sizeof(T7500_ACPI_HEADER));
  for (I = 0; I < EntryCount; ++I) NewEntries[I] = OldEntries[I];
  NewEntries[FadtIndex] = (UINT64)(UINTN)NewFadt;

  CopyMem(NewRsdt, OldRsdt, sizeof(T7500_ACPI_HEADER));
  NewRsdt->Length = (UINT32)RsdtLength;
  NewRsdt->Checksum = 0;
  NewRsdtEntries = (UINT32 *)((UINT8 *)NewRsdt + sizeof(T7500_ACPI_HEADER));
  for (I = 0; I < RsdtCount; ++I) NewRsdtEntries[I] = OldRsdtEntries[I];
  NewRsdtEntries[RsdtFadtIndex] = (UINT32)(UINTN)NewFadt;
  NewRsdt->Checksum = Checksum8(NewRsdt, RsdtLength);

  Dsdt32 = (UINT32)(UINTN)NewDsdt;
  Dsdt64 = (UINT64)(UINTN)NewDsdt;
  CopyMem((UINT8 *)NewFadt + FADT_DSDT_OFFSET, &Dsdt32, sizeof(Dsdt32));
  CopyMem((UINT8 *)NewFadt + FADT_X_DSDT_OFFSET, &Dsdt64, sizeof(Dsdt64));
  NewFadt->Checksum = 0;
  NewFadt->Checksum = Checksum8(NewFadt, FadtLength);
  NewXsdt->Checksum = Checksum8(NewXsdt, XsdtLength);

  CopyMem(NewRsdp, OldRsdp, sizeof(T7500_RSDP));
  NewRsdp->Signature = ACPI_SIG_RSDP;
  NewRsdp->Revision = 2;
  NewRsdp->Length = sizeof(T7500_RSDP);
  NewRsdp->RsdtAddress = (UINT32)(UINTN)NewRsdt;
  NewRsdp->XsdtAddress = (UINT64)(UINTN)NewXsdt;
  NewRsdp->Checksum = 0;
  NewRsdp->ExtendedChecksum = 0;
  NewRsdp->Checksum = Checksum8(NewRsdp, 20);
  NewRsdp->ExtendedChecksum = Checksum8(NewRsdp, sizeof(T7500_RSDP));

  if (!ChecksumValid(NewDsdt, DsdtLength) ||
      !ChecksumValid(NewFadt, FadtLength) ||
      !ChecksumValid(NewXsdt, XsdtLength) ||
      !ChecksumValid(NewRsdt, RsdtLength) ||
      !ChecksumValid(NewRsdp, sizeof(T7500_RSDP))) {
    gBS->FreePages(Allocation, Pages);
    Print(L"ERROR: private ACPI table checksum self-test failed.\n");
    return EFI_COMPROMISED_DATA;
  }

  Print(L"Original DSDT=%016lx; embedded DSDT=%p len=%u checksum=valid\n",
        OldDsdtAddress, NewDsdt, (UINT32)DsdtLength);
  Print(L"Cloned FADT=%p len=%u; both DSDT pointers updated.\n",
        NewFadt, (UINT32)FadtLength);
  Print(L"Private XSDT=%p entries=%u; RSDT=%p entries=%u.\n",
        NewXsdt, (UINT32)EntryCount, NewRsdt, (UINT32)RsdtCount);
  Print(L"Original firmware ACPI tables remain untouched in memory.\n");

  Status = gBS->InstallConfigurationTable(&gEfiAcpi20TableGuid, NewRsdp);
  if (EFI_ERROR(Status)) {
    gBS->FreePages(Allocation, Pages);
    Print(L"ERROR: installing private ACPI 2.0 root failed: %r\n", Status);
    return Status;
  }
  Status = gBS->InstallConfigurationTable(&gEfiAcpiTableGuid, NewRsdp);
  if (EFI_ERROR(Status)) {
    Print(L"WARNING: ACPI 2.0 root is installed but ACPI 1.0 alias update failed: %r\n", Status);
    return Status;
  }
  Print(L"PASS: embedded Root Port 3 DSDT is now advertised through private RSDP/XSDT.\n");
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI UefiMain(IN EFI_HANDLE ImageHandle, IN EFI_SYSTEM_TABLE *SystemTable) {
  (VOID)ImageHandle;
  (VOID)SystemTable;
  Print(L"\n=== T7500 ROOT PORT 3 ACPI DSDT HANDOFF ===\n");
  return InstallPrivateRoot();
}
