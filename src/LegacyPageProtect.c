// SPDX-License-Identifier: GPL-3.0-or-later
/** Minimal x86-64 identity-map page protection for the T7500 EFI handoff. */
#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include "Bar1Log.h"

#define PT_PRESENT       BIT0
#define PT_WRITABLE      BIT1
#define PT_LARGE         BIT7
#define PT_PAT_LARGE     BIT12
#define PT_ADDR_4K       0x000FFFFFFFFFF000ULL
#define PT_ADDR_2M       0x000FFFFFFFE00000ULL
#define PT_ADDR_1G       0x000FFFFFC0000000ULL
#define PT_HIGH_FLAGS    0xFFF0000000000000ULL
#define PT_PARENT_FLAGS  (0xE27ULL | 0x87F0000000000000ULL)
#define PT_CR4_LA57      BIT12
#define PT_2M_SIZE       0x200000ULL
#define PT_1G_SIZE       0x40000000ULL

typedef struct {
  volatile UINT64 *Entry;
  UINTN Level;
  UINT64 Translation;
  BOOLEAN Writable;
  UINT64 TableAddress;
} PT_LEAF;

STATIC VOID
FlushTlbPage(IN UINT64 Address)
{
#if defined(__GNUC__) || defined(__clang__)
  __asm__ __volatile__("invlpg (%0)" : : "r"((VOID *)(UINTN)Address) : "memory");
#else
  // Reloading CR3 flushes non-global translations on toolchains without
  // an INVLPG intrinsic. The project CI currently targets GCC/X64.
  AsmWriteCr3(AsmReadCr3());
#endif
}

STATIC UINTN
PagingLevels(VOID)
{
  return ((AsmReadCr4() & PT_CR4_LA57) != 0) ? 5 : 4;
}

STATIC EFI_STATUS
WalkIdentity(
  IN UINT64 VirtualAddress,
  OUT PT_LEAF *Leaf
  )
{
  UINT64 Cr3, TableAddress, EntryValue, OffsetMask, Physical;
  volatile UINT64 *Table;
  volatile UINT64 *Entry;
  UINTN Level, Shift, Index;
  BOOLEAN Writable;

  if (Leaf == NULL) return EFI_INVALID_PARAMETER;
  ZeroMem(Leaf, sizeof(*Leaf));

  Cr3 = AsmReadCr3() & PT_ADDR_4K;
  TableAddress = Cr3;
  Writable = TRUE;

  for (Level = PagingLevels(); Level > 0; --Level) {
    Shift = 12 + ((Level - 1) * 9);
    Index = (UINTN)((VirtualAddress >> Shift) & 0x1FF);
    Table = (volatile UINT64 *)(UINTN)TableAddress;
    Entry = &Table[Index];
    EntryValue = *Entry;

    if ((EntryValue & PT_PRESENT) == 0) return EFI_NO_MAPPING;
    if ((EntryValue & PT_WRITABLE) == 0) Writable = FALSE;

    if ((Level == 3) && ((EntryValue & PT_LARGE) != 0)) {
      OffsetMask = PT_1G_SIZE - 1;
      Physical = (EntryValue & PT_ADDR_1G) | (VirtualAddress & OffsetMask);
      Leaf->Entry = Entry;
      Leaf->TableAddress = TableAddress;
      Leaf->Level = Level;
      Leaf->Translation = Physical;
      Leaf->Writable = Writable;
      return (Physical == VirtualAddress) ? EFI_SUCCESS : EFI_UNSUPPORTED;
    }

    if ((Level == 2) && ((EntryValue & PT_LARGE) != 0)) {
      OffsetMask = PT_2M_SIZE - 1;
      Physical = (EntryValue & PT_ADDR_2M) | (VirtualAddress & OffsetMask);
      Leaf->Entry = Entry;
      Leaf->TableAddress = TableAddress;
      Leaf->Level = Level;
      Leaf->Translation = Physical;
      Leaf->Writable = Writable;
      return (Physical == VirtualAddress) ? EFI_SUCCESS : EFI_UNSUPPORTED;
    }

    if (Level == 1) {
      Physical = (EntryValue & PT_ADDR_4K) | (VirtualAddress & (EFI_PAGE_SIZE - 1));
      Leaf->Entry = Entry;
      Leaf->TableAddress = TableAddress;
      Leaf->Level = Level;
      Leaf->Translation = Physical;
      Leaf->Writable = Writable;
      return (Physical == VirtualAddress) ? EFI_SUCCESS : EFI_UNSUPPORTED;
    }

    TableAddress = EntryValue & PT_ADDR_4K;
  }

  return EFI_UNSUPPORTED;
}

STATIC EFI_STATUS
CheckWritableTablePage(IN UINT64 TableAddress)
{
  PT_LEAF Mapping;
  EFI_STATUS Status;

  Status = WalkIdentity(TableAddress, &Mapping);
  if (EFI_ERROR(Status)) return Status;
  if (Mapping.Translation != TableAddress || !Mapping.Writable) {
    return EFI_ACCESS_DENIED;
  }
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
AllocateIdentityTablePage(OUT EFI_PHYSICAL_ADDRESS *Address)
{
  EFI_STATUS Status;
  EFI_PHYSICAL_ADDRESS Maximum;
  PT_LEAF Leaf;

  if (Address == NULL) return EFI_INVALID_PARAMETER;
  Maximum = 0xFFFFFFFFULL;
  Status = gBS->AllocatePages(AllocateMaxAddress, EfiBootServicesData, 1, &Maximum);
  if (EFI_ERROR(Status)) return Status;

  Status = WalkIdentity(Maximum, &Leaf);
  if (EFI_ERROR(Status) || Leaf.Translation != Maximum || !Leaf.Writable) {
    gBS->FreePages(Maximum, 1);
    Bar1LogPrint(L"PAGE TABLE: allocated page %016lx is not writable identity-mapped memory (%r).\n",
                 Maximum, Status);
    return EFI_UNSUPPORTED;
  }

  ZeroMem((VOID *)(UINTN)Maximum, EFI_PAGE_SIZE);
  *Address = Maximum;
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
SplitOneGigabytePage(IN PT_LEAF *Leaf)
{
  EFI_STATUS Status;
  EFI_PHYSICAL_ADDRESS NewTable;
  UINT64 OldEntry, Base, Flags, NewEntry;
  volatile UINT64 *Entries;
  UINTN Index;

  if (Leaf == NULL || Leaf->Entry == NULL || Leaf->Level != 3) {
    return EFI_INVALID_PARAMETER;
  }
  Status = CheckWritableTablePage(Leaf->TableAddress);
  if (EFI_ERROR(Status)) return Status;

  OldEntry = *Leaf->Entry;
  if ((OldEntry & (PT_PRESENT | PT_LARGE)) != (PT_PRESENT | PT_LARGE)) {
    return EFI_COMPROMISED_DATA;
  }

  Status = AllocateIdentityTablePage(&NewTable);
  if (EFI_ERROR(Status)) return Status;

  Entries = (volatile UINT64 *)(UINTN)NewTable;
  Base = OldEntry & PT_ADDR_1G;
  Flags = OldEntry & (0xFFFULL | PT_PAT_LARGE | PT_HIGH_FLAGS);
  for (Index = 0; Index < 512; ++Index) {
    Entries[Index] = (Base + ((UINT64)Index * PT_2M_SIZE)) |
                     Flags | PT_LARGE;
  }

  NewEntry = NewTable | (OldEntry & PT_PARENT_FLAGS);
  *Leaf->Entry = NewEntry;
  FlushTlbPage(Leaf->Translation & ~(PT_1G_SIZE - 1));
  Bar1LogPrint(L"PAGE TABLE: split identity 1-GiB mapping at %016lx into 512 2-MiB entries.\n",
               Leaf->Translation & ~(PT_1G_SIZE - 1));
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
SplitTwoMegabytePage(IN PT_LEAF *Leaf)
{
  EFI_STATUS Status;
  EFI_PHYSICAL_ADDRESS NewTable;
  UINT64 OldEntry, Base, Flags, NewEntry;
  volatile UINT64 *Entries;
  UINTN Index;

  if (Leaf == NULL || Leaf->Entry == NULL || Leaf->Level != 2) {
    return EFI_INVALID_PARAMETER;
  }
  Status = CheckWritableTablePage(Leaf->TableAddress);
  if (EFI_ERROR(Status)) return Status;

  OldEntry = *Leaf->Entry;
  if ((OldEntry & (PT_PRESENT | PT_LARGE)) != (PT_PRESENT | PT_LARGE)) {
    return EFI_COMPROMISED_DATA;
  }

  Status = AllocateIdentityTablePage(&NewTable);
  if (EFI_ERROR(Status)) return Status;

  Entries = (volatile UINT64 *)(UINTN)NewTable;
  Base = OldEntry & PT_ADDR_2M;
  Flags = (OldEntry & (0xFFFULL | PT_HIGH_FLAGS)) & ~PT_LARGE;
  // In a large PDE, PAT is bit 12; in a 4-KiB PTE, PAT is bit 7.
  if ((OldEntry & PT_PAT_LARGE) != 0) Flags |= PT_LARGE;

  for (Index = 0; Index < 512; ++Index) {
    Entries[Index] = (Base + ((UINT64)Index * EFI_PAGE_SIZE)) | Flags;
  }

  NewEntry = NewTable | (OldEntry & PT_PARENT_FLAGS);
  *Leaf->Entry = NewEntry;
  FlushTlbPage(Leaf->Translation & ~(PT_2M_SIZE - 1));
  Bar1LogPrint(L"PAGE TABLE: split identity 2-MiB mapping at %016lx into 512 4-KiB entries.\n",
               Leaf->Translation & ~(PT_2M_SIZE - 1));
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
LegacyInspectIdentityRange(
  IN EFI_PHYSICAL_ADDRESS Base,
  IN UINT64 Length,
  OUT BOOLEAN *AllMapped,
  OUT BOOLEAN *AllWritable
  )
{
  UINT64 Address, End;
  PT_LEAF Leaf;
  EFI_STATUS Status;

  if (AllMapped == NULL || AllWritable == NULL || Length == 0 ||
      (Base & (EFI_PAGE_SIZE - 1)) != 0 ||
      (Length & (EFI_PAGE_SIZE - 1)) != 0 ||
      Base > MAX_UINT64 - Length) return EFI_INVALID_PARAMETER;

  *AllMapped = TRUE;
  *AllWritable = TRUE;
  End = Base + Length;
  for (Address = Base; Address < End; Address += EFI_PAGE_SIZE) {
    Status = WalkIdentity(Address, &Leaf);
    if (Status == EFI_NO_MAPPING) {
      *AllMapped = FALSE;
      *AllWritable = FALSE;
      return EFI_SUCCESS;
    }
    if (EFI_ERROR(Status)) return Status;
    if (!Leaf.Writable) *AllWritable = FALSE;
  }
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
LegacyProtectIdentityRange(
  IN EFI_PHYSICAL_ADDRESS Base,
  IN UINT64 Length,
  OUT UINTN *ProtectedPages,
  OUT UINTN *AlreadyAbsentPages
  )
{
  UINT64 Address, End, EntryValue;
  PT_LEAF Leaf;
  EFI_STATUS Status;
  UINTN Protected, Absent;

  if (ProtectedPages == NULL || AlreadyAbsentPages == NULL ||
      Length == 0 ||
      (Base & (EFI_PAGE_SIZE - 1)) != 0 ||
      (Length & (EFI_PAGE_SIZE - 1)) != 0 ||
      Base > MAX_UINT64 - Length) return EFI_INVALID_PARAMETER;

  Protected = 0;
  Absent = 0;
  End = Base + Length;

  for (Address = Base; Address < End; Address += EFI_PAGE_SIZE) {
    for (;;) {
      Status = WalkIdentity(Address, &Leaf);
      if (Status == EFI_NO_MAPPING) {
        // Flush even pre-existing/protocol-created non-present mappings so
        // no stale translation survives on the current processor.
        FlushTlbPage(Address);
        ++Absent;
        break;
      }
      if (EFI_ERROR(Status)) return Status;

      if (Leaf.Level == 3) {
        Status = SplitOneGigabytePage(&Leaf);
        if (EFI_ERROR(Status)) return Status;
        continue;
      }
      if (Leaf.Level == 2) {
        Status = SplitTwoMegabytePage(&Leaf);
        if (EFI_ERROR(Status)) return Status;
        continue;
      }
      if (Leaf.Level != 1 || Leaf.Entry == NULL) {
        return EFI_COMPROMISED_DATA;
      }
      Status = CheckWritableTablePage(Leaf.TableAddress);
      if (EFI_ERROR(Status)) return Status;

      EntryValue = *Leaf.Entry;
      if ((EntryValue & PT_PRESENT) == 0) {
        ++Absent;
      } else {
        *Leaf.Entry = EntryValue & ~PT_PRESENT;
        FlushTlbPage(Address);
        if ((*Leaf.Entry & PT_PRESENT) != 0) return EFI_DEVICE_ERROR;
        ++Protected;
      }
      break;
    }
  }

  *ProtectedPages = Protected;
  *AlreadyAbsentPages = Absent;
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
LegacyRemapIdentityRange(
  IN EFI_PHYSICAL_ADDRESS Base,
  IN UINT64 Length,
  IN EFI_PHYSICAL_ADDRESS ShadowBase
  )
{
  UINT64 Address, End, ShadowAddress, EntryValue;
  PT_LEAF Leaf;
  EFI_STATUS Status;

  if (Length == 0 ||
      (Base & (EFI_PAGE_SIZE - 1)) != 0 ||
      (Length & (EFI_PAGE_SIZE - 1)) != 0 ||
      (ShadowBase & (EFI_PAGE_SIZE - 1)) != 0 ||
      Base > MAX_UINT64 - Length ||
      ShadowBase > MAX_UINT64 - Length ||
      (ShadowBase & ~PT_ADDR_4K) != 0) return EFI_INVALID_PARAMETER;

  End = Base + Length;
  for (Address = Base; Address < End; Address += EFI_PAGE_SIZE) {
    ShadowAddress = ShadowBase + (Address - Base);
    for (;;) {
      Status = WalkIdentity(Address, &Leaf);
      if (EFI_ERROR(Status)) return Status;
      if (Leaf.Translation != Address) return EFI_UNSUPPORTED;
      if (Leaf.Level == 3) {
        Status = SplitOneGigabytePage(&Leaf);
        if (EFI_ERROR(Status)) return Status;
        continue;
      }
      if (Leaf.Level == 2) {
        Status = SplitTwoMegabytePage(&Leaf);
        if (EFI_ERROR(Status)) return Status;
        continue;
      }
      if (Leaf.Level != 1 || Leaf.Entry == NULL) return EFI_COMPROMISED_DATA;
      Status = CheckWritableTablePage(Leaf.TableAddress);
      if (EFI_ERROR(Status)) return Status;
      EntryValue = *Leaf.Entry;
      if ((EntryValue & PT_PRESENT) == 0) return EFI_NO_MAPPING;
      *Leaf.Entry = (EntryValue & ~PT_ADDR_4K) | ShadowAddress;
      FlushTlbPage(Address);
      if ((*Leaf.Entry & PT_ADDR_4K) != ShadowAddress) return EFI_DEVICE_ERROR;
      break;
    }
  }
  return EFI_SUCCESS;
}
