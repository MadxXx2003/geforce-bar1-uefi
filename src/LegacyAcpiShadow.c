// SPDX-License-Identifier: GPL-3.0-or-later
/* Shadow the EBDA/BIOS discovery view; preserve copied bytes and PTE flags. */
#include <Uefi.h>
#include <Guid/Acpi.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include "Bar1Log.h"
#include "LegacyPageProtect.h"
#include "LegacyAcpiShadow.h"

#define LEGACY_BIOS_BASE    0xE0000ULL
#define LEGACY_BIOS_LENGTH  0x20000ULL
#define EBDA_SCAN_LENGTH    0x400ULL
#define MAX_LEGACY_PHYSICAL 0xFFFFFFFFULL

STATIC UINT8 Checksum8(IN CONST VOID *Buffer, IN UINTN Length) {
  CONST UINT8 *Bytes = (CONST UINT8 *)Buffer;
  UINT8 Sum = 0; UINTN Index;
  for (Index = 0; Index < Length; ++Index) Sum = (UINT8)(Sum + Bytes[Index]);
  return Sum;
}

STATIC EFI_STATUS AllocateShadow(IN UINTN Pages, OUT EFI_PHYSICAL_ADDRESS *Address) {
  EFI_STATUS Status; EFI_PHYSICAL_ADDRESS Maximum; BOOLEAN Mapped, Writable;
  if (Pages == 0 || Address == NULL) return EFI_INVALID_PARAMETER;
  Maximum = MAX_LEGACY_PHYSICAL;
  Status = gBS->AllocatePages(AllocateMaxAddress, EfiRuntimeServicesData, Pages, &Maximum);
  if (EFI_ERROR(Status)) return Status;
  Status = LegacyInspectIdentityRange(Maximum, EFI_PAGES_TO_SIZE(Pages), &Mapped, &Writable);
  if (EFI_ERROR(Status) || !Mapped || !Writable) {
    gBS->FreePages(Maximum, Pages); return EFI_UNSUPPORTED;
  }
  *Address = Maximum; return EFI_SUCCESS;
}

/* Windows may scan the whole EBDA/BIOS range and accept an RSDP
 * found after the first candidate. Invalidate every copied firmware
 * signature before placing our private RSDP at the scan-range start. */
STATIC UINTN InvalidateRsdpSignatures(
  IN OUT UINT8 *Buffer,
  IN UINTN StartOffset,
  IN UINTN ScanLength
  )
{
  STATIC CONST CHAR8 InvalidSignature[8] = { 'X', 'S', 'D', ' ', 'P', 'T', 'R', ' ' };
  UINTN Offset;
  UINTN Count = 0;

  if (Buffer == NULL || StartOffset > ScanLength) return 0;
  for (Offset = StartOffset; Offset <= ScanLength && ScanLength - Offset >= 8; Offset += 16) {
    if (CompareMem(Buffer + Offset, "RSD PTR ", 8) == 0) {
      CopyMem(Buffer + Offset, InvalidSignature, sizeof(InvalidSignature));
      ++Count;
    }
  }
  return Count;
}

STATIC EFI_STATUS FindPrivateRsdp(OUT CONST UINT8 **RsdpBytes, OUT UINTN *RsdpLength) {
  UINTN Index;
  CONST UINT8 *Acpi10 = NULL, *Acpi20 = NULL;

  if (RsdpBytes == NULL || RsdpLength == NULL) return EFI_INVALID_PARAMETER;
  *RsdpBytes = NULL; *RsdpLength = 0;
  for (Index = 0; Index < gST->NumberOfTableEntries; ++Index) {
    EFI_CONFIGURATION_TABLE *Entry = &gST->ConfigurationTable[Index];
    if (CompareGuid(&Entry->VendorGuid, &gEfiAcpi20TableGuid)) {
      Acpi20 = (CONST UINT8 *)Entry->VendorTable;
    } else if (CompareGuid(&Entry->VendorGuid, &gEfiAcpiTableGuid)) {
      Acpi10 = (CONST UINT8 *)Entry->VendorTable;
    }
  }
  // Our ACPI handoff deliberately publishes one identical private RSDP for
  // both GUIDs. A split pair could make Windows choose a stale table graph.
  if (Acpi20 == NULL || Acpi10 == NULL || Acpi20 != Acpi10 ||
      CompareMem(Acpi20, "RSD PTR ", 8) != 0 ||
      Checksum8(Acpi20, 20) != 0) return EFI_COMPROMISED_DATA;

  {
    UINT32 Length;
    CopyMem(&Length, Acpi20 + 20, sizeof(Length));
    if (Length < 36 || Length > 4096 || Checksum8(Acpi20, Length) != 0)
      return EFI_COMPROMISED_DATA;
    *RsdpBytes = Acpi20;
    *RsdpLength = Length;
  }
  return EFI_SUCCESS;
}

STATIC EFI_STATUS ValidateAcpiTable(
  IN CONST UINT8 *Table,
  IN CONST CHAR8 *Signature,
  IN UINT32 MinimumLength,
  IN UINT32 MaximumLength,
  OUT UINT32 *TableLength
  )
{
  UINT32 Length;
  if (Table == NULL || Signature == NULL || TableLength == NULL ||
      CompareMem(Table, Signature, 4) != 0) return EFI_COMPROMISED_DATA;
  CopyMem(&Length, Table + 4, sizeof(Length));
  if (Length < MinimumLength || Length > MaximumLength ||
      Checksum8(Table, Length) != 0) return EFI_COMPROMISED_DATA;
  *TableLength = Length;
  return EFI_SUCCESS;
}

STATIC EFI_STATUS ValidateAnyAcpiTable(
  IN CONST UINT8 *Table,
  OUT UINT32 *TableLength
  )
{
  UINT32 Length;
  if (Table == NULL || TableLength == NULL) return EFI_INVALID_PARAMETER;
  CopyMem(&Length, Table + 4, sizeof(Length));
  if (Length < 36 || Length > 0x1000000 ||
      Checksum8(Table, Length) != 0) return EFI_COMPROMISED_DATA;
  *TableLength = Length;
  return EFI_SUCCESS;
}

/* Independently re-walk the advertised EFI ACPI graph immediately before
 * Windows is started. This verifies the exact path Windows documents:
 * EFI configuration table -> RSDP -> XSDT -> FADT -> DSDT. */
STATIC EFI_STATUS ValidatePrivateAcpiChain(
  IN CONST UINT8 *Rsdp,
  IN UINTN RsdpLength
  )
{
  CONST UINT8 *Xsdt, *Fadt = NULL, *Dsdt;
  UINT64 XsdtAddress, DsdtAddress, FadtAddress = 0;
  UINT32 XsdtLength, FadtLength, DsdtLength, TableLength;
  UINTN EntryCount, Index, FadtCount = 0, RsdtFadtCount = 0;
  UINTN XsdtDsdtCount = 0, RsdtDsdtCount = 0;
  UINT32 Dsdt32;
  UINT64 Dsdt64;

  if (Rsdp == NULL || RsdpLength < 36) return EFI_INVALID_PARAMETER;
  CopyMem(&XsdtAddress, Rsdp + 24, sizeof(XsdtAddress));
  if (XsdtAddress == 0) return EFI_COMPROMISED_DATA;
  Xsdt = (CONST UINT8 *)(UINTN)XsdtAddress;
  if (EFI_ERROR(ValidateAcpiTable(Xsdt, "XSDT", 36, 0x10000, &XsdtLength)) ||
      ((XsdtLength - 36) % sizeof(UINT64)) != 0) return EFI_COMPROMISED_DATA;

  EntryCount = (XsdtLength - 36) / sizeof(UINT64);
  for (Index = 0; Index < EntryCount; ++Index) {
    UINT64 Address;
    CONST UINT8 *Table;
    CopyMem(&Address, Xsdt + 36 + (Index * sizeof(UINT64)), sizeof(Address));
    if (Address == 0) return EFI_COMPROMISED_DATA;
    Table = (CONST UINT8 *)(UINTN)Address;
    if (EFI_ERROR(ValidateAnyAcpiTable(Table, &TableLength)))
      return EFI_COMPROMISED_DATA;
    Bar1LogPrint(L"ACPI VERIFY: XSDT[%u] sig=%c%c%c%c @ %016lx len=%u checksum=valid.\\n",
                 (UINT32)Index, Table[0], Table[1], Table[2], Table[3], Address, TableLength);
    if (CompareMem(Table, "FACP", 4) == 0) {
      Fadt = Table;
      FadtAddress = Address;
      ++FadtCount;
    }
  }
  if (FadtCount != 1 || Fadt == NULL ||
      EFI_ERROR(ValidateAcpiTable(Fadt, "FACP", 148, 4096, &FadtLength)))
    return EFI_COMPROMISED_DATA;

  CopyMem(&Dsdt32, Fadt + 40, sizeof(Dsdt32));
  CopyMem(&Dsdt64, Fadt + 140, sizeof(Dsdt64));
  // This project deliberately places the replacement DSDT below 4 GiB,
  // therefore both legacy and extended FADT pointers must identify it.
  if (Dsdt32 == 0 || Dsdt64 == 0 || Dsdt64 != (UINT64)Dsdt32)
    return EFI_COMPROMISED_DATA;
  DsdtAddress = Dsdt64;
  if (DsdtAddress == 0) return EFI_COMPROMISED_DATA;
  Dsdt = (CONST UINT8 *)(UINTN)DsdtAddress;
  if (EFI_ERROR(ValidateAcpiTable(Dsdt, "DSDT", 36, 0x100000, &DsdtLength)))
    return EFI_COMPROMISED_DATA;

  // Validate the compatibility RSDT as well; the XSDT remains authoritative
  // for a revision-2 RSDP and is the table Windows prefers when both exist.
  {
    UINT32 RsdtAddress, RsdtLength;
    CONST UINT8 *Rsdt;
    CopyMem(&RsdtAddress, Rsdp + 16, sizeof(RsdtAddress));
    if (RsdtAddress == 0) return EFI_COMPROMISED_DATA;
    Rsdt = (CONST UINT8 *)(UINTN)RsdtAddress;
    if (EFI_ERROR(ValidateAcpiTable(Rsdt, "RSDT", 36, 0x10000, &RsdtLength)) ||
        ((RsdtLength - 36) % sizeof(UINT32)) != 0) return EFI_COMPROMISED_DATA;
    {
      UINTN Count = (RsdtLength - 36) / sizeof(UINT32);
      for (Index = 0; Index < Count; ++Index) {
        UINT32 Address;
        CONST UINT8 *Table;
        CopyMem(&Address, Rsdt + 36 + (Index * sizeof(UINT32)), sizeof(Address));
        if (Address == 0) return EFI_COMPROMISED_DATA;
        Table = (CONST UINT8 *)(UINTN)Address;
        if (EFI_ERROR(ValidateAnyAcpiTable(Table, &TableLength)))
          return EFI_COMPROMISED_DATA;
        Bar1LogPrint(L"ACPI VERIFY: RSDT[%u] sig=%c%c%c%c @ %08x len=%u checksum=valid.\\n",
                     (UINT32)Index, Table[0], Table[1], Table[2], Table[3], Address, TableLength);
        if (CompareMem(Table, "FACP", 4) == 0) {
          ++RsdtFadtCount;
          if ((UINT64)Address != FadtAddress) return EFI_COMPROMISED_DATA;
        }
        if (CompareMem(Table, "DSDT", 4) == 0) {
          ++RsdtDsdtCount;
          if ((UINT64)Address != DsdtAddress) return EFI_COMPROMISED_DATA;
        }
      }
    }
  }
  if (RsdtFadtCount != 1) return EFI_COMPROMISED_DATA;
  // If a root table directly advertises the DSDT, it must not retain the
  // retired firmware DSDT pointer.
  for (Index = 0; Index < EntryCount; ++Index) {
    UINT64 Address;
    CONST UINT8 *Table;
    CopyMem(&Address, Xsdt + 36 + (Index * sizeof(UINT64)), sizeof(Address));
    Table = (CONST UINT8 *)(UINTN)Address;
    if (CompareMem(Table, "DSDT", 4) == 0) {
      ++XsdtDsdtCount;
      if (Address != DsdtAddress) return EFI_COMPROMISED_DATA;
    }
  }
  Bar1LogPrint(L"ACPI VERIFY: FADT=%016lx DSDT=%016lx; direct DSDT entries XSDT=%u RSDT=%u.\\n",
               FadtAddress, DsdtAddress, (UINT32)XsdtDsdtCount, (UINT32)RsdtDsdtCount);
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI LegacyAcpiShadowInstall(VOID) {
  EFI_STATUS Status; UINT16 EbdaSegment;
  EFI_PHYSICAL_ADDRESS EbdaBase, EbdaPage, EbdaShadow, BiosShadow;
  UINTN EbdaPages, BiosPages, EbdaOffset, RsdpLength;
  UINT64 EbdaLength; BOOLEAN Mapped, Writable;
  CONST UINT8 *PrivateRsdp; UINT8 *EbdaCopy, *BiosCopy;
  UINTN EbdaInvalidated, BiosInvalidated;

  Status = LegacyInspectIdentityRange(0, EFI_PAGE_SIZE, &Mapped, &Writable);
  if (EFI_ERROR(Status) || !Mapped) {
    Bar1LogPrint(L"LEGACY SHADOW: BDA identity page unavailable (%r).\n", Status);
    return EFI_UNSUPPORTED;
  }
  EbdaSegment = *(volatile UINT16 *)(UINTN)0x40E;
  if (EbdaSegment < 0x8000 || EbdaSegment >= 0xA000) {
    Bar1LogPrint(L"LEGACY SHADOW: invalid EBDA segment 0x%04x.\n", EbdaSegment);
    return EFI_COMPROMISED_DATA;
  }
  EbdaBase = (EFI_PHYSICAL_ADDRESS)EbdaSegment << 4;
  if (EbdaBase < 0x80000 || EbdaBase + EBDA_SCAN_LENGTH > 0xA0000) {
    Bar1LogPrint(L"LEGACY SHADOW: EBDA scan range crosses conventional-memory boundary (%016lx).\n", EbdaBase);
    return EFI_COMPROMISED_DATA;
  }
  EbdaPage = EbdaBase & ~(EFI_PAGE_SIZE - 1);
  EbdaOffset = (UINTN)(EbdaBase - EbdaPage);
  EbdaPages = EFI_SIZE_TO_PAGES(EbdaOffset + EBDA_SCAN_LENGTH);
  EbdaLength = EFI_PAGES_TO_SIZE(EbdaPages);
  BiosPages = EFI_SIZE_TO_PAGES(LEGACY_BIOS_LENGTH);

  Status = LegacyInspectIdentityRange(EbdaPage, EbdaLength, &Mapped, &Writable);
  if (EFI_ERROR(Status) || !Mapped) {
    Bar1LogPrint(L"LEGACY SHADOW: EBDA pages not identity mapped (%r).\n", Status);
    return EFI_UNSUPPORTED;
  }
  Status = LegacyInspectIdentityRange(LEGACY_BIOS_BASE, LEGACY_BIOS_LENGTH, &Mapped, &Writable);
  if (EFI_ERROR(Status) || !Mapped) {
    Bar1LogPrint(L"LEGACY SHADOW: BIOS window not identity mapped (%r).\n", Status);
    return EFI_UNSUPPORTED;
  }
  Status = FindPrivateRsdp(&PrivateRsdp, &RsdpLength);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"LEGACY SHADOW: private UEFI RSDP invalid/unavailable (%r).\n", Status);
    return Status;
  }
  Status = ValidatePrivateAcpiChain(PrivateRsdp, RsdpLength);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"LEGACY SHADOW: EFI RSDP/XSDT/FADT/DSDT chain failed validation (%r).\n", Status);
    return Status;
  }
  Bar1LogEvent(L"LEGACY SHADOW: EFI ACPI20/ACPI10 GUIDs share one valid private RSDP; XSDT/FADT/DSDT chain verified");
  if (RsdpLength > EBDA_SCAN_LENGTH) return EFI_BAD_BUFFER_SIZE;

  Status = AllocateShadow(EbdaPages, &EbdaShadow);
  if (EFI_ERROR(Status)) return Status;
  Status = AllocateShadow(BiosPages, &BiosShadow);
  if (EFI_ERROR(Status)) { gBS->FreePages(EbdaShadow, EbdaPages); return Status; }

  EbdaCopy = (UINT8 *)(UINTN)EbdaShadow;
  BiosCopy = (UINT8 *)(UINTN)BiosShadow;
  CopyMem(EbdaCopy, (VOID *)(UINTN)EbdaPage, (UINTN)EbdaLength);
  CopyMem(BiosCopy, (VOID *)(UINTN)LEGACY_BIOS_BASE, (UINTN)LEGACY_BIOS_LENGTH);

  // Retire every old RSDP signature in both copied scan ranges. If even one
  // old signature survives later in the BIOS window, Windows may follow its
  // original FADT and DSDT instead of our replacement chain.
  EbdaInvalidated = InvalidateRsdpSignatures(EbdaCopy, EbdaOffset,
                                               EbdaOffset + EBDA_SCAN_LENGTH);
  BiosInvalidated = InvalidateRsdpSignatures(BiosCopy, 0,
                                               (UINTN)LEGACY_BIOS_LENGTH);

  // Publish our private root pointer at the first legal scan position.
  CopyMem(EbdaCopy + EbdaOffset, (VOID *)PrivateRsdp, RsdpLength);
  CopyMem(BiosCopy, (VOID *)PrivateRsdp, RsdpLength);
  if (Checksum8(EbdaCopy + EbdaOffset, RsdpLength) != 0 ||
      Checksum8(BiosCopy, RsdpLength) != 0) {
    gBS->FreePages(BiosShadow, BiosPages); gBS->FreePages(EbdaShadow, EbdaPages);
    return EFI_COMPROMISED_DATA;
  }

  Status = LegacyRemapIdentityRange(EbdaPage, EbdaLength, EbdaShadow);
  if (EFI_ERROR(Status)) {
    // A range remap may fail after changing earlier PTEs. Keep both shadow
    // allocations alive so no partial mapping can reference freed memory.
    Bar1LogPrint(L"LEGACY SHADOW: EBDA remap failed (%r); allocations retained.\n", Status); return Status;
  }
  Status = LegacyRemapIdentityRange(LEGACY_BIOS_BASE, LEGACY_BIOS_LENGTH, BiosShadow);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"LEGACY SHADOW: BIOS remap failed (%r); EBDA shadow remains active.\n", Status);
    return Status;
  }
  Bar1LogPrint(L"LEGACY SHADOW: EBDA %016lx-%016lx => %016lx (%u pages).\n",
               EbdaPage, EbdaPage + EbdaLength - 1, EbdaShadow, (UINT32)EbdaPages);
  Bar1LogPrint(L"LEGACY SHADOW: BIOS E0000-FFFFF => %016lx (%u pages).\n",
               BiosShadow, (UINT32)BiosPages);
  Bar1LogPrint(L"LEGACY SHADOW: invalidated %u EBDA and %u BIOS RSDP signatures.\n",
               (UINT32)EbdaInvalidated, (UINT32)BiosInvalidated);
  Bar1LogEvent(L"LEGACY ACPI shadow active; old RSDP signatures retired from both scan windows");
  return EFI_SUCCESS;
}
