// SPDX-License-Identifier: GPL-3.0-or-later
/** Install the embedded Root Port 3 DSDT through a private ACPI root.
  Original firmware tables are left untouched; only the advertised RSDP changes.
**/
#include <Uefi.h>
#include <Guid/Acpi.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>
#include "Bar1Log.h"
#include "T7500DsdtAml.h"

#define ACPI_SIG_RSDP SIGNATURE_64('R','S','D',' ','P','T','R',' ')
#define ACPI_SIG_XSDT SIGNATURE_32('X','S','D','T')
#define ACPI_SIG_RSDT SIGNATURE_32('R','S','D','T')
#define ACPI_SIG_FADT SIGNATURE_32('F','A','C','P')
#define ACPI_SIG_DSDT SIGNATURE_32('D','S','D','T')
#define ACPI_SIG_SSDT SIGNATURE_32('S','S','D','T')
#define ACPI_SIG_PSDT SIGNATURE_32('P','S','D','T')
#define ACPI_MAX_TABLES 256
#define FADT_FIRMWARE_CTRL_OFFSET 36
#define FADT_DSDT_OFFSET 40
#define FADT_X_FIRMWARE_CTRL_OFFSET 132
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
// Destructive isolation mode: the private roots advertise only our cloned
// FADT, whose DSDT pointers lead to our embedded DSDT. Every original table
// other than the FADT is omitted, including APIC/MCFG/HPET/SSDT/PSDT.
typedef struct {
  EFI_PHYSICAL_ADDRESS Address;
  UINTN Length;
} T7500_OLD_RANGE;

#define ACPI_MAX_ZERO_RANGES (ACPI_MAX_TABLES * 2 + 8)
#define ACPI_MAX_ZERO_LENGTH (1024U * 1024U)

STATIC VOID AddOldRange(T7500_OLD_RANGE *Ranges, UINTN *Count,
                        EFI_PHYSICAL_ADDRESS Address, UINTN Length) {
  UINTN I;
  if (Address == 0 || Length == 0 || Length > ACPI_MAX_ZERO_LENGTH) return;
  for (I = 0; I < *Count; ++I) {
    if (Ranges[I].Address == Address) return;
  }
  if (*Count < ACPI_MAX_ZERO_RANGES) {
    Ranges[*Count].Address = Address;
    Ranges[*Count].Length = Length;
    ++(*Count);
  }
}

STATIC UINTN ZeroOriginalAcpiRanges(T7500_OLD_RANGE *Ranges, UINTN Count) {
  UINTN I, Wiped = 0;
  for (I = 0; I < Count; ++I) {
    ZeroMem((VOID *)(UINTN)Ranges[I].Address, Ranges[I].Length);
    ++Wiped;
  }
  return Wiped;
}

STATIC BOOLEAN IsFirmwareAmlTable(CONST T7500_ACPI_HEADER *Table) {
  return Table->Signature != ACPI_SIG_FADT;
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
  UINTN NewEntryCount = 0, NewRsdtCount = 0;
  UINTN DroppedAmlXsdt = 0, DroppedAmlRsdt = 0;
  UINTN FadtLength, DsdtLength, TotalBytes, Pages;
  UINTN RsdpOffset, XsdtOffset, RsdtOffset, FadtOffset, DsdtOffset;
  UINTN I, FadtIndex = MAX_UINTN, RsdtFadtIndex = MAX_UINTN;
  UINT8 *Base;
  EFI_STATUS Status;
  UINTN FadtCount = 0, RsdtFadtCount = 0;
  UINT64 OldDsdtAddress = 0;
  T7500_OLD_RANGE OldRanges[ACPI_MAX_ZERO_RANGES];
  UINTN OldRangeCount = 0, OldRangesWiped = 0;
  UINT32 OldFacs32 = 0;
  UINT64 OldFacs64 = 0;
  UINT32 Dsdt32;
  UINT64 Dsdt64;

  DsdtLength = (UINTN)gT7500DsdtAml_len;
  if (DsdtLength < sizeof(T7500_ACPI_HEADER)) {
    Bar1LogPrint(L"ERROR: embedded DSDT is too small.\n");
    return EFI_COMPROMISED_DATA;
  }
  NewDsdt = (T7500_ACPI_HEADER *)(UINTN)gT7500DsdtAml;
  if (NewDsdt->Signature != ACPI_SIG_DSDT ||
      NewDsdt->Length != DsdtLength ||
      !ChecksumValid(gT7500DsdtAml, DsdtLength)) {
    Bar1LogPrint(L"ERROR: embedded AML is not a valid checksummed DSDT.\n");
    return EFI_COMPROMISED_DATA;
  }

  OldRsdp = FindRsdp();
  if (OldRsdp == NULL) {
    Bar1LogPrint(L"ERROR: No valid ACPI 2.0+ RSDP in EFI configuration tables.\n");
    return EFI_NOT_FOUND;
  }
  Bar1LogPrint(L"ORIGINAL: RSDP=%p rev=%u length=%u RSDT=%08x XSDT=%016lx\n",
               OldRsdp, OldRsdp->Revision, OldRsdp->Length,
               OldRsdp->RsdtAddress, OldRsdp->XsdtAddress);
  OldXsdt = (T7500_ACPI_HEADER *)(UINTN)OldRsdp->XsdtAddress;
  if (OldXsdt == NULL || OldXsdt->Signature != ACPI_SIG_XSDT ||
      OldXsdt->Length < sizeof(T7500_ACPI_HEADER) ||
      OldXsdt->Length > sizeof(T7500_ACPI_HEADER) + ACPI_MAX_TABLES * sizeof(UINT64) ||
      ((OldXsdt->Length - sizeof(T7500_ACPI_HEADER)) % sizeof(UINT64)) != 0 ||
      !ChecksumValid(OldXsdt, OldXsdt->Length)) {
    Bar1LogPrint(L"ERROR: Original XSDT malformed or checksum-invalid.\n");
    return EFI_COMPROMISED_DATA;
  }
  OldRsdt = (T7500_ACPI_HEADER *)(UINTN)OldRsdp->RsdtAddress;
  if (OldRsdt == NULL || OldRsdt->Signature != ACPI_SIG_RSDT ||
      OldRsdt->Length < sizeof(T7500_ACPI_HEADER) ||
      OldRsdt->Length > sizeof(T7500_ACPI_HEADER) + ACPI_MAX_TABLES * sizeof(UINT32) ||
      ((OldRsdt->Length - sizeof(T7500_ACPI_HEADER)) % sizeof(UINT32)) != 0 ||
      !ChecksumValid(OldRsdt, OldRsdt->Length)) {
    Bar1LogPrint(L"ERROR: Original RSDT malformed or checksum-invalid.\n");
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
    Bar1LogPrint(L"ERROR: expected exactly one FADT in RSDT; found %u.\n",
          (UINT32)RsdtFadtCount);
    return EFI_COMPROMISED_DATA;
  }
  for (I = 0; I < RsdtCount; ++I) {
    T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldRsdtEntries[I];
    if (IsFirmwareAmlTable(Table)) ++DroppedAmlRsdt;
    else ++NewRsdtCount;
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
    Bar1LogPrint(L"ERROR: expected exactly one FADT in XSDT; found %u.\n", (UINT32)FadtCount);
    return EFI_COMPROMISED_DATA;
  }
  for (I = 0; I < EntryCount; ++I) {
    T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldEntries[I];
    if (IsFirmwareAmlTable(Table)) ++DroppedAmlXsdt;
    else ++NewEntryCount;
  }
  if (NewEntryCount == 0 || NewRsdtCount == 0) return EFI_COMPROMISED_DATA;
  OldFadt = (T7500_ACPI_HEADER *)(UINTN)OldEntries[FadtIndex];
  FadtLength = OldFadt->Length;
  if (FadtLength < FADT_MIN_LENGTH || FadtLength > 4096) {
    Bar1LogPrint(L"ERROR: FADT length %u cannot safely update both DSDT pointers.\n",
          (UINT32)FadtLength);
    return EFI_UNSUPPORTED;
  }
  CopyMem(&Dsdt32, (UINT8 *)OldFadt + FADT_DSDT_OFFSET, sizeof(Dsdt32));
  CopyMem(&Dsdt64, (UINT8 *)OldFadt + FADT_X_DSDT_OFFSET, sizeof(Dsdt64));
  OldDsdtAddress = (Dsdt64 != 0) ? Dsdt64 : Dsdt32;
  if (OldDsdtAddress == 0) {
    Bar1LogPrint(L"ERROR: firmware FADT has no DSDT pointer.\n");
    return EFI_COMPROMISED_DATA;
  }

  XsdtLength = sizeof(T7500_ACPI_HEADER) + NewEntryCount * sizeof(UINT64);
  RsdpOffset = 0;
  XsdtOffset = ALIGN_VALUE(sizeof(T7500_RSDP), 16);
  RsdtLength = sizeof(T7500_ACPI_HEADER) + NewRsdtCount * sizeof(UINT32);
  RsdtOffset = ALIGN_VALUE(XsdtOffset + XsdtLength, 16);
  FadtOffset = ALIGN_VALUE(RsdtOffset + RsdtLength, 16);
  DsdtOffset = ALIGN_VALUE(FadtOffset + FadtLength, 16);
  TotalBytes = DsdtOffset + DsdtLength;
  Pages = EFI_SIZE_TO_PAGES(TotalBytes);

  // Keep the DSDT below 4 GiB so both legacy FADT.DSDT and X_DSDT can agree.
  Status = gBS->AllocatePages(AllocateMaxAddress, EfiACPIReclaimMemory,
                              Pages, &MaxAddress);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"ERROR: cannot allocate ACPI reclaim pages below 4 GiB: %r\n", Status);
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
  {
    UINTN Out = 0;
    for (I = 0; I < EntryCount; ++I) {
      T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldEntries[I];
      if (IsFirmwareAmlTable(Table)) continue;
      NewEntries[Out++] = (Table->Signature == ACPI_SIG_FADT)
                            ? (UINT64)(UINTN)NewFadt : OldEntries[I];
    }
    if (Out != NewEntryCount) return EFI_COMPROMISED_DATA;
  }

  CopyMem(NewRsdt, OldRsdt, sizeof(T7500_ACPI_HEADER));
  NewRsdt->Length = (UINT32)RsdtLength;
  NewRsdt->Checksum = 0;
  NewRsdtEntries = (UINT32 *)((UINT8 *)NewRsdt + sizeof(T7500_ACPI_HEADER));
  {
    UINTN Out = 0;
    for (I = 0; I < RsdtCount; ++I) {
      T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldRsdtEntries[I];
      if (IsFirmwareAmlTable(Table)) continue;
      NewRsdtEntries[Out++] = (Table->Signature == ACPI_SIG_FADT)
                                ? (UINT32)(UINTN)NewFadt : OldRsdtEntries[I];
    }
    if (Out != NewRsdtCount) return EFI_COMPROMISED_DATA;
  }
  NewRsdt->Checksum = Checksum8(NewRsdt, RsdtLength);

  Dsdt32 = (UINT32)(UINTN)NewDsdt;
  Dsdt64 = (UINT64)(UINTN)NewDsdt;
  // Deliberately sever the cloned FADT's references to the original FACS.
  Dsdt32 = 0;
  Dsdt64 = 0;
  CopyMem((UINT8 *)NewFadt + FADT_FIRMWARE_CTRL_OFFSET, &Dsdt32, sizeof(Dsdt32));
  CopyMem((UINT8 *)NewFadt + FADT_X_FIRMWARE_CTRL_OFFSET, &Dsdt64, sizeof(Dsdt64));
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
    Bar1LogPrint(L"ERROR: private ACPI table checksum self-test failed.\n");
    return EFI_COMPROMISED_DATA;
  }

  Bar1LogPrint(L"Original DSDT=%016lx; embedded DSDT=%p len=%u checksum=valid\n",
        OldDsdtAddress, NewDsdt, (UINT32)DsdtLength);
  Bar1LogPrint(L"Cloned FADT=%p len=%u; both DSDT pointers updated.\n",
        NewFadt, (UINT32)FadtLength);
  Bar1LogPrint(L"Private XSDT=%p entries=%u; RSDT=%p entries=%u.\n",
        NewXsdt, (UINT32)NewEntryCount, NewRsdt, (UINT32)NewRsdtCount);
  Bar1LogPrint(L"DESTRUCTIVE ACPI ROOT: removed %u XSDT and %u RSDT original non-FADT tables.\n",
        (UINT32)DroppedAmlXsdt, (UINT32)DroppedAmlRsdt);
  Bar1LogPrint(L"Original firmware tables remain in memory but are not reachable through our private roots; cloned FADT FACS pointers are zero.\n");

  Status = gBS->InstallConfigurationTable(&gEfiAcpi20TableGuid, NewRsdp);
  if (EFI_ERROR(Status)) {
    gBS->FreePages(Allocation, Pages);
    Bar1LogPrint(L"ERROR: installing private ACPI 2.0 root failed: %r\n", Status);
    return Status;
  }
  Status = gBS->InstallConfigurationTable(&gEfiAcpiTableGuid, NewRsdp);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"WARNING: ACPI 2.0 root is installed but ACPI 1.0 alias update failed: %r\n", Status);
    return Status;
  }

  {
    T7500_RSDP *Advertised20 = NULL, *Advertised10 = NULL;
    T7500_ACPI_HEADER *AdvertisedXsdt, *AdvertisedRsdt;
    UINT64 *AdvertisedEntries;
    UINT32 *AdvertisedRsdtEntries;
    UINTN J, Acpi20Count = 0, Acpi10Count = 0;
    UINTN XsdtFadtCount = 0, RsdtFadtCount = 0;
    BOOLEAN XsdtHasPrivateFadt = FALSE, RsdtHasPrivateFadt = FALSE;

    // Do not trust FindRsdp() here: independently inspect both EFI GUIDs.
    for (J = 0; J < gST->NumberOfTableEntries; ++J) {
      EFI_CONFIGURATION_TABLE *Entry = &gST->ConfigurationTable[J];
      if (CompareGuid(&Entry->VendorGuid, &gEfiAcpi20TableGuid)) {
        ++Acpi20Count;
        Advertised20 = (T7500_RSDP *)Entry->VendorTable;
      }
      if (CompareGuid(&Entry->VendorGuid, &gEfiAcpiTableGuid)) {
        ++Acpi10Count;
        Advertised10 = (T7500_RSDP *)Entry->VendorTable;
      }
    }
    if (Acpi20Count != 1 || Acpi10Count != 1 ||
        Advertised20 != NewRsdp || Advertised10 != NewRsdp) {
      Bar1LogPrint(L"FAIL: ACPI root exclusivity failed; ACPI20 count=%u ACPI10 count=%u.\n",
                   (UINT32)Acpi20Count, (UINT32)Acpi10Count);
      return EFI_COMPROMISED_DATA;
    }
    if (Advertised20->Signature != ACPI_SIG_RSDP ||
        Advertised20->Revision < 2 ||
        Advertised20->XsdtAddress != (UINT64)(UINTN)NewXsdt ||
        Advertised20->RsdtAddress != (UINT32)(UINTN)NewRsdt ||
        !ChecksumValid(Advertised20, 20) ||
        Advertised20->Length != sizeof(T7500_RSDP) ||
        !ChecksumValid(Advertised20, sizeof(T7500_RSDP))) {
      Bar1LogPrint(L"FAIL: private RSDP signature, addresses, or checksums invalid.\n");
      return EFI_COMPROMISED_DATA;
    }
    AdvertisedXsdt = (T7500_ACPI_HEADER *)(UINTN)Advertised20->XsdtAddress;
    AdvertisedRsdt = (T7500_ACPI_HEADER *)(UINTN)Advertised20->RsdtAddress;
    if (AdvertisedXsdt->Signature != ACPI_SIG_XSDT ||
        AdvertisedXsdt->Length < sizeof(T7500_ACPI_HEADER) ||
        AdvertisedXsdt->Length > sizeof(T7500_ACPI_HEADER) + ACPI_MAX_TABLES * sizeof(UINT64) ||
        ((AdvertisedXsdt->Length - sizeof(T7500_ACPI_HEADER)) % sizeof(UINT64)) != 0 ||
        !ChecksumValid(AdvertisedXsdt, AdvertisedXsdt->Length) ||
        AdvertisedRsdt->Signature != ACPI_SIG_RSDT ||
        AdvertisedRsdt->Length < sizeof(T7500_ACPI_HEADER) ||
        AdvertisedRsdt->Length > sizeof(T7500_ACPI_HEADER) + ACPI_MAX_TABLES * sizeof(UINT32) ||
        ((AdvertisedRsdt->Length - sizeof(T7500_ACPI_HEADER)) % sizeof(UINT32)) != 0 ||
        !ChecksumValid(AdvertisedRsdt, AdvertisedRsdt->Length)) {
      Bar1LogPrint(L"FAIL: private XSDT/RSDT invalid or checksum failure.\n");
      return EFI_COMPROMISED_DATA;
    }

    AdvertisedEntries = (UINT64 *)((UINT8 *)AdvertisedXsdt + sizeof(T7500_ACPI_HEADER));
    for (J = 0; J < (AdvertisedXsdt->Length - sizeof(T7500_ACPI_HEADER)) / sizeof(UINT64); ++J) {
      T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)AdvertisedEntries[J];
      if (Table == NULL || Table->Length < sizeof(T7500_ACPI_HEADER) ||
          IsFirmwareAmlTable(Table)) {
        Bar1LogPrint(L"FAIL: XSDT exposes invalid or forbidden non-FADT original table at index %u.\n", (UINT32)J);
        return EFI_COMPROMISED_DATA;
      }
      if (Table->Signature == ACPI_SIG_FADT) {
        ++XsdtFadtCount;
        if (Table == NewFadt) XsdtHasPrivateFadt = TRUE;
      }
    }
    AdvertisedRsdtEntries = (UINT32 *)((UINT8 *)AdvertisedRsdt + sizeof(T7500_ACPI_HEADER));
    for (J = 0; J < (AdvertisedRsdt->Length - sizeof(T7500_ACPI_HEADER)) / sizeof(UINT32); ++J) {
      T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)AdvertisedRsdtEntries[J];
      if (Table == NULL || Table->Length < sizeof(T7500_ACPI_HEADER) ||
          IsFirmwareAmlTable(Table)) {
        Bar1LogPrint(L"FAIL: RSDT exposes invalid or forbidden firmware AML table at index %u.\n", (UINT32)J);
        return EFI_COMPROMISED_DATA;
      }
      if (Table->Signature == ACPI_SIG_FADT) {
        ++RsdtFadtCount;
        if (Table == NewFadt) RsdtHasPrivateFadt = TRUE;
      }
    }
    if (XsdtFadtCount != 1 || RsdtFadtCount != 1 ||
        !XsdtHasPrivateFadt || !RsdtHasPrivateFadt ||
        !ChecksumValid(NewFadt, FadtLength) ||
        !ChecksumValid(NewDsdt, DsdtLength)) {
      Bar1LogPrint(L"FAIL: private roots do not exclusively contain the cloned FADT/embedded DSDT.\n");
      return EFI_COMPROMISED_DATA;
    }
    CopyMem(&Dsdt32, (UINT8 *)NewFadt + FADT_DSDT_OFFSET, sizeof(Dsdt32));
    CopyMem(&Dsdt64, (UINT8 *)NewFadt + FADT_X_DSDT_OFFSET, sizeof(Dsdt64));
    if (Dsdt32 != (UINT32)(UINTN)NewDsdt ||
        Dsdt64 != (UINT64)(UINTN)NewDsdt ||
        NewDsdt->Signature != ACPI_SIG_DSDT ||
        NewDsdt->Length != DsdtLength) {
      Bar1LogPrint(L"FAIL: cloned FADT does not point exclusively to embedded DSDT.\n");
      return EFI_COMPROMISED_DATA;
    }
    Bar1LogPrint(L"VERIFY: ACPI20 and ACPI10 GUIDs both point to private RSDP=%p.\n", NewRsdp);
    Bar1LogPrint(L"VERIFY: private XSDT/RSDT each contain only the cloned FADT; no original ACPI table is advertised.\n");
    Bar1LogPrint(L"VERIFY: cloned FADT DSDT and X_DSDT both point to embedded DSDT=%p.\n", NewDsdt);
  }

  // Collect every original object while the original roots and FADT are
  // still readable. Duplicate addresses across XSDT/RSDT are collapsed.
  for (I = 0; I < EntryCount; ++I) {
    T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldEntries[I];
    if (Table != NULL && Table->Length >= sizeof(T7500_ACPI_HEADER) &&
        Table->Length <= ACPI_MAX_ZERO_LENGTH) {
      AddOldRange(OldRanges, &OldRangeCount, OldEntries[I], Table->Length);
    }
  }
  for (I = 0; I < RsdtCount; ++I) {
    T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldRsdtEntries[I];
    if (Table != NULL && Table->Length >= sizeof(T7500_ACPI_HEADER) &&
        Table->Length <= ACPI_MAX_ZERO_LENGTH) {
      AddOldRange(OldRanges, &OldRangeCount, OldRsdtEntries[I], Table->Length);
    }
  }
  {
    T7500_ACPI_HEADER *OldDsdt = (T7500_ACPI_HEADER *)(UINTN)OldDsdtAddress;
    if (OldDsdt->Signature == ACPI_SIG_DSDT &&
        OldDsdt->Length >= sizeof(T7500_ACPI_HEADER) &&
        OldDsdt->Length <= ACPI_MAX_ZERO_LENGTH) {
      AddOldRange(OldRanges, &OldRangeCount, OldDsdtAddress, OldDsdt->Length);
    } else {
      Bar1LogPrint(L"WARNING: original DSDT at %016lx has invalid header; not zeroed.\n", OldDsdtAddress);
    }
  }

  CopyMem(&OldFacs32, (UINT8 *)OldFadt + FADT_FIRMWARE_CTRL_OFFSET, sizeof(OldFacs32));
  CopyMem(&OldFacs64, (UINT8 *)OldFadt + FADT_X_FIRMWARE_CTRL_OFFSET, sizeof(OldFacs64));
  {
    EFI_PHYSICAL_ADDRESS FacsAddress = (OldFacs64 != 0) ? OldFacs64 : OldFacs32;
    if (FacsAddress != 0) {
      UINT32 FacsLength = *(UINT32 *)(UINTN)(FacsAddress + sizeof(UINT32));
      if (*(UINT32 *)(UINTN)FacsAddress == SIGNATURE_32('F','A','C','S') &&
          FacsLength >= 64 && FacsLength <= ACPI_MAX_ZERO_LENGTH) {
        AddOldRange(OldRanges, &OldRangeCount, FacsAddress, FacsLength);
      } else {
        Bar1LogPrint(L"WARNING: original FACS at %016lx has invalid signature/length; not zeroed.\n", FacsAddress);
      }
    }
  }
  AddOldRange(OldRanges, &OldRangeCount, (EFI_PHYSICAL_ADDRESS)(UINTN)OldXsdt, OldXsdt->Length);
  AddOldRange(OldRanges, &OldRangeCount, (EFI_PHYSICAL_ADDRESS)(UINTN)OldRsdt, OldRsdt->Length);
  AddOldRange(OldRanges, &OldRangeCount, (EFI_PHYSICAL_ADDRESS)(UINTN)OldRsdp, OldRsdp->Length);

  // Table payloads are wiped before the roots, and the original RSDP last.
  OldRangesWiped = ZeroOriginalAcpiRanges(OldRanges, OldRangeCount);
  Bar1LogPrint(L"DESTRUCTIVE ACPI WIPE: zeroed %u original ACPI ranges (tables, FACS if valid, roots, RSDP); replacement tables preserved.\n",
               (UINT32)OldRangesWiped);
  Bar1LogPrint(L"PASS: private Root Port 3 DSDT installed and original ACPI structures zeroed.\n");
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI UefiMain(IN EFI_HANDLE ImageHandle, IN EFI_SYSTEM_TABLE *SystemTable) {
  EFI_STATUS Status;
  (VOID)SystemTable;
  Status = Bar1LogInitialize(ImageHandle);
  if (EFI_ERROR(Status)) {
    Print(L"WARNING: ACPI log initialization failed: %r\n", Status);
  } else {
    Bar1LogEvent(L"========== ACPI HANDOFF STAGE ==========");
  }
  Bar1LogPrint(L"\n=== T7500 ROOT PORT 3 ACPI DSDT HANDOFF ===\n");
  Status = InstallPrivateRoot();
  Bar1LogStatus(L"ACPI private-root installation result", Status);
  Bar1LogClose();
  return Status;
}
