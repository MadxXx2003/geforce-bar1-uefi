// SPDX-License-Identifier: GPL-3.0-or-later
/** T7500 ACPI root-table handoff stage 1.
  Installs a private RSDP/XSDT but preserves all firmware table payloads.
  This is intentionally an audit scaffold; PCI0._CRS is not edited here.
**/
#include <Uefi.h>
#include <Guid/Acpi.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>

#define ACPI_SIG_RSDP SIGNATURE_64('R','S','D',' ','P','T','R',' ')
#define ACPI_SIG_XSDT SIGNATURE_32('X','S','D','T')
#define ACPI_SIG_FADT SIGNATURE_32('F','A','C','P')
#define ACPI_SIG_DSDT SIGNATURE_32('D','S','D','T')
#define ACPI_MAX_TABLES 256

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
  T7500_ACPI_HEADER *OldXsdt, *NewXsdt, *Fadt, *Dsdt;
  UINT64 *OldEntries, *NewEntries;
  EFI_PHYSICAL_ADDRESS Allocation = 0;
  UINTN EntryCount, XsdtLength, TotalBytes, Pages, I;
  UINT8 *Base;
  EFI_STATUS Status;
  UINTN FadtCount = 0;
  UINT64 DsdtAddress = 0;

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
  EntryCount = (OldXsdt->Length - sizeof(T7500_ACPI_HEADER)) / sizeof(UINT64);
  if (EntryCount == 0 || EntryCount > ACPI_MAX_TABLES) return EFI_COMPROMISED_DATA;
  XsdtLength = sizeof(T7500_ACPI_HEADER) + EntryCount * sizeof(UINT64);
  TotalBytes = sizeof(T7500_RSDP) + 15 + XsdtLength;
  Pages = EFI_SIZE_TO_PAGES(TotalBytes);
  Status = gBS->AllocatePages(AllocateAnyPages, EfiACPIReclaimMemory, Pages, &Allocation);
  if (EFI_ERROR(Status)) {
    Print(L"ERROR: ACPI reclaim-memory allocation failed: %r\n", Status);
    return Status;
  }
  Base = (UINT8 *)(UINTN)Allocation;
  ZeroMem(Base, EFI_PAGES_TO_SIZE(Pages));
  NewRsdp = (T7500_RSDP *)Base;
  NewXsdt = (T7500_ACPI_HEADER *)(UINTN)ALIGN_VALUE(
    (UINTN)(Base + sizeof(T7500_RSDP)), 16);
  OldEntries = (UINT64 *)((UINT8 *)OldXsdt + sizeof(T7500_ACPI_HEADER));
  NewEntries = (UINT64 *)((UINT8 *)NewXsdt + sizeof(T7500_ACPI_HEADER));
  CopyMem(NewXsdt, OldXsdt, sizeof(T7500_ACPI_HEADER));
  NewXsdt->Signature = ACPI_SIG_XSDT;
  NewXsdt->Length = (UINT32)XsdtLength;
  NewXsdt->Checksum = 0;

  for (I = 0; I < EntryCount; ++I) {
    T7500_ACPI_HEADER *Table = (T7500_ACPI_HEADER *)(UINTN)OldEntries[I];
    if (Table == NULL || Table->Length < sizeof(T7500_ACPI_HEADER)) {
      gBS->FreePages(Allocation, Pages);
      return EFI_COMPROMISED_DATA;
    }
    NewEntries[I] = OldEntries[I];
    Print(L"XSDT[%03u] %c%c%c%c len=%u addr=%016lx\n", (UINT32)I,
      (CHAR16)(Table->Signature & 0xFF),
      (CHAR16)((Table->Signature >> 8) & 0xFF),
      (CHAR16)((Table->Signature >> 16) & 0xFF),
      (CHAR16)((Table->Signature >> 24) & 0xFF),
      Table->Length, OldEntries[I]);
    if (Table->Signature == ACPI_SIG_FADT) {
      UINT32 Dsdt32 = 0;
      UINT64 Dsdt64 = 0;
      Fadt = Table;
      ++FadtCount;
      if (Fadt->Length >= 44) CopyMem(&Dsdt32, (UINT8 *)Fadt + 40, sizeof(Dsdt32));
      if (Fadt->Length >= 148) CopyMem(&Dsdt64, (UINT8 *)Fadt + 140, sizeof(Dsdt64));
      DsdtAddress = (Dsdt64 != 0) ? Dsdt64 : Dsdt32;
    }
  }
  NewXsdt->Checksum = Checksum8(NewXsdt, XsdtLength);
  if (DsdtAddress != 0) {
    Dsdt = (T7500_ACPI_HEADER *)(UINTN)DsdtAddress;
    if (Dsdt->Signature == ACPI_SIG_DSDT &&
        Dsdt->Length >= sizeof(T7500_ACPI_HEADER)) {
      Print(L"FADT->DSDT addr=%016lx len=%u rev=%u checksum=%s\n",
        DsdtAddress, Dsdt->Length, Dsdt->Revision,
        ChecksumValid(Dsdt, Dsdt->Length) ? L"valid" : L"INVALID");
    } else {
      Print(L"WARNING: FADT DSDT pointer does not reference a valid DSDT header.\n");
    }
  } else Print(L"WARNING: No DSDT pointer found in FADT.\n");

  CopyMem(NewRsdp, OldRsdp, sizeof(T7500_RSDP));
  NewRsdp->Signature = ACPI_SIG_RSDP;
  NewRsdp->Revision = 2;
  NewRsdp->Length = sizeof(T7500_RSDP);
  NewRsdp->XsdtAddress = (UINT64)(UINTN)NewXsdt;
  NewRsdp->Checksum = 0;
  NewRsdp->ExtendedChecksum = 0;
  NewRsdp->Checksum = Checksum8(NewRsdp, 20);
  NewRsdp->ExtendedChecksum = Checksum8(NewRsdp, sizeof(T7500_RSDP));

  Print(L"Original RSDP=%p XSDT=%p entries=%u FADT=%u\n",
    OldRsdp, OldXsdt, (UINT32)EntryCount, (UINT32)FadtCount);
  Print(L"Private RSDP=%p XSDT=%p len=%u\n", NewRsdp, NewXsdt, (UINT32)XsdtLength);
  Print(L"NOTICE: original table payloads retained; DSDT and PCI0._CRS are NOT changed.\n");

  Status = gBS->InstallConfigurationTable(&gEfiAcpi20TableGuid, NewRsdp);
  if (EFI_ERROR(Status)) {
    gBS->FreePages(Allocation, Pages);
    return Status;
  }
  Status = gBS->InstallConfigurationTable(&gEfiAcpiTableGuid, NewRsdp);
  if (EFI_ERROR(Status)) {
    Print(L"WARNING: ACPI 2.0 installed but ACPI 1.0 alias update failed: %r\n", Status);
    return Status;
  }
  Print(L"PASS: private ACPI RSDP/XSDT installed; backing pages use ACPI reclaim memory.\n");
  return EFI_SUCCESS;
}
EFI_STATUS EFIAPI UefiMain(IN EFI_HANDLE ImageHandle, IN EFI_SYSTEM_TABLE *SystemTable) {
  (VOID)ImageHandle;
  (VOID)SystemTable;
  Print(L"\n=== T7500 ACPI ROOT HANDOFF STAGE 1 ===\n");
  return InstallPrivateRoot();
}
