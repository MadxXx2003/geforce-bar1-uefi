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
  if (RsdpBytes == NULL || RsdpLength == NULL) return EFI_INVALID_PARAMETER;
  *RsdpBytes = NULL; *RsdpLength = 0;
  for (Index = 0; Index < gST->NumberOfTableEntries; ++Index) {
    EFI_CONFIGURATION_TABLE *Entry = &gST->ConfigurationTable[Index];
    if (CompareGuid(&Entry->VendorGuid, &gEfiAcpi20TableGuid)) {
      CONST UINT8 *Bytes = (CONST UINT8 *)Entry->VendorTable; UINT32 Length;
      if (Bytes == NULL || CompareMem(Bytes, "RSD PTR ", 8) != 0 ||
          Checksum8(Bytes, 20) != 0) return EFI_COMPROMISED_DATA;
      CopyMem(&Length, Bytes + 20, sizeof(Length));
      if (Length < 36 || Length > 4096 || Checksum8(Bytes, Length) != 0)
        return EFI_COMPROMISED_DATA;
      *RsdpBytes = Bytes; *RsdpLength = Length; return EFI_SUCCESS;
    }
  }
  return EFI_NOT_FOUND;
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
    Bar1LogPrint(L"LEGACY SHADOW: EBDA scan range crosses conventional-memory boundary (%016lx).\\n", EbdaBase);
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
  Bar1LogPrint(L"LEGACY SHADOW: invalidated %u EBDA and %u BIOS RSDP signatures.\\n",
               (UINT32)EbdaInvalidated, (UINT32)BiosInvalidated);
  Bar1LogEvent(L"LEGACY ACPI shadow active; old RSDP signatures retired from both scan windows");
  return EFI_SUCCESS;
}
