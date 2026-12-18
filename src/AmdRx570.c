// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  Clover-oriented AMD Polaris Resizable BAR preflight.

  The T7500 has legacy BIOS firmware. This application is expected to be
  launched by Clover, which supplies the UEFI environment. Do not assume
  native DXE GCD services are present.

  This machine-specific path performs only the minimum target discovery,
  validation and transaction work for RX 570 04:00.0 and upstream bridge
  00:07.0. Verbose platform-wide PCI, root-bridge and ACPI diagnostics are
  intentionally excluded from the runtime path.
**/
#include <Uefi.h>
#include <Protocol/PciIo.h>
#include <Protocol/PciRootBridgeIo.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>
#include "Bar1Log.h"
#include "AmdVbe.h"
#include <Library/UefiLib.h>
#include <Library/MemoryAllocationLib.h>
#include <IndustryStandard/Acpi10.h>

#define AMD_VENDOR_ID              0x1002
#define AMD_POLARIS_DEVICE_ID      0x67DF
#define PCI_CFG_VENDOR_DEVICE      0x00
#define PCI_CFG_COMMAND            0x04
#define PCI_CFG_HEADER_TYPE        0x0E
#define PCI_CFG_BAR0               0x10
#define PCI_CFG_BUS_NUMBERS        0x18
#define PCI_CFG_PREF_WINDOW        0x24
#define PCI_CFG_PREF_BASE_UPPER    0x28
#define PCI_CFG_PREF_LIMIT_UPPER   0x2C
#define PCI_EXT_CAP_START          0x100
#define PCI_EXT_CAP_END            0x1000
#define PCI_EXT_CAP_ID_REBAR       0x0015
#define PCI_HEADER_TYPE_MASK       0x7F
#define PCI_HEADER_TYPE_BRIDGE     0x01
#define PCI_BAR_MEM_TYPE_MASK      0x06
#define PCI_BAR_MEM_TYPE_64        0x04
#define PCI_BAR_MEM_PREFETCH       0x08
#define REBAR_BAR_INDEX_MASK       0x07
#define REBAR_SIZE_SHIFT           8
#define REBAR_SIZE_MASK            0x1F
#define REBAR_4G_SIZE_INDEX        12

typedef struct {
  EFI_HANDLE Handle;
  EFI_PCI_IO_PROTOCOL *PciIo;
  UINTN Segment;
  UINTN Bus;
  UINTN Device;
  UINTN Function;
  UINT32 VendorDevice;
  UINT8 HeaderType;
} AMD_PCI_RECORD;

STATIC
EFI_STATUS
Read32(EFI_PCI_IO_PROTOCOL *PciIo, UINTN Offset, UINT32 *Value)
{
  if (PciIo == NULL || Value == NULL) return EFI_INVALID_PARAMETER;
  return PciIo->Pci.Read(PciIo, EfiPciIoWidthUint32, Offset, 1, Value);
}


#define PCI_CFG_STATUS_COMMAND  0x04

STATIC
EFI_STATUS
FindRebarBar0(
  EFI_PCI_IO_PROTOCOL *PciIo,
  UINT32 *Capability,
  UINT32 *Control,
  UINTN *CapabilityOffset
  )
{
  UINTN Offset;
  UINT32 Header;
  UINT32 Cap;
  UINT32 Ctrl;
  UINTN Count;
  UINTN Entry;
  UINTN Guard;

  if (Capability == NULL || Control == NULL || CapabilityOffset == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  Offset = PCI_EXT_CAP_START;
  Guard = 0;
  while (Offset >= PCI_EXT_CAP_START && Offset <= PCI_EXT_CAP_END - 4 &&
         Guard++ < 256) {
    if (EFI_ERROR(Read32(PciIo, Offset, &Header)) || Header == 0 ||
        Header == 0xFFFFFFFF) {
      break;
    }
    Bar1LogPrint(L"  PCIe ExtCap offset=0x%03x id=0x%04x version=%u next=0x%03x\n",
          Offset, Header & 0xFFFF, (Header >> 16) & 0xF, (Header >> 20) & 0xFFF);
    if ((Header & 0xFFFF) == PCI_EXT_CAP_ID_REBAR) {
      if (EFI_ERROR(Read32(PciIo, Offset + 4, &Cap)) ||
          EFI_ERROR(Read32(PciIo, Offset + 8, &Ctrl))) {
        return EFI_DEVICE_ERROR;
      }

      // Number of entries is in Control(0)[7:5]; BAR index is in
      // each control register [2:0]. Capability register [31:4]
      // is the supported-size bitmap (bit 12 means 4 GiB).
      // PCIe r6.0 ReBAR Control[7:5] encodes NBAR minus one.
      // A zero field therefore means one resizable BAR entry, not zero.
      Count = ((Ctrl >> 5) & 0x7) + 1;
      if (Count > 6) return EFI_COMPROMISED_DATA;

      Bar1LogPrint(L"  ReBAR capability has %u BAR entries\n", Count);
      for (Entry = 0; Entry < Count; Entry++) {
        if (Entry == 0) {
          if (EFI_ERROR(Read32(PciIo, Offset + 4, &Cap)) ||
              EFI_ERROR(Read32(PciIo, Offset + 8, &Ctrl))) {
            return EFI_DEVICE_ERROR;
          }
        } else {
          if (EFI_ERROR(Read32(PciIo, Offset + 4 + Entry * 8, &Cap)) ||
              EFI_ERROR(Read32(PciIo, Offset + 8 + Entry * 8, &Ctrl))) {
            return EFI_DEVICE_ERROR;
          }
        }
        Bar1LogPrint(L"    ReBAR entry[%u] BAR=%u supported=0x%06x currentSelector=%u\n",
              Entry, Ctrl & REBAR_BAR_INDEX_MASK, Cap >> 4,
              (Ctrl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK);
        if ((Ctrl & REBAR_BAR_INDEX_MASK) == 0) {
          *Capability = Cap;
          *Control = Ctrl;
          *CapabilityOffset = Offset + 4 + Entry * 8;
          return EFI_SUCCESS;
        }
      }
      return EFI_NOT_FOUND;
    }
    {
      UINTN Next = (Header >> 20) & 0xFFF;
      if (Next == 0 || Next <= Offset || (Next & 3) != 0) break;
      Offset = Next;
    }
  }
  return EFI_NOT_FOUND;
}

#define AMD_TARGET_BAR0_BASE       0x0000000300000000ULL
#define AMD_TARGET_BAR0_SIZE       0x0000000100000000ULL
#define AMD_TARGET_BAR2_BASE       0x0000000400000000ULL
#define AMD_TARGET_BAR2_SIZE       0x0000000000200000ULL
// Both 16-bit halves of the 64-bit prefetch window carry the 64-bit type bit.
// Base=0x0001, limit=0x0011; upper dwords are 3 and 4 respectively.
// The previous 0x00100001 omitted the limit half's type bit (bit 16).
#define AMD_TARGET_PREF_LOW        0x00110001U
#define AMD_TARGET_PREF_BASE_HI    0x00000003U
#define AMD_TARGET_PREF_LIMIT_HI   0x00000004U

STATIC
EFI_STATUS
Write32(EFI_PCI_IO_PROTOCOL *PciIo, UINTN Offset, UINT32 Value)
{
  EFI_STATUS Status;
  if (PciIo == NULL) return EFI_INVALID_PARAMETER;
  Bar1LogPciWrite((UINT32)Offset, Value, 32, TRUE, EFI_SUCCESS);
  Status = PciIo->Pci.Write(PciIo, EfiPciIoWidthUint32, Offset, 1, &Value);
  Bar1LogPciWrite((UINT32)Offset, Value, 32, FALSE, Status);
  return Status;
}


STATIC
EFI_STATUS
Write16(EFI_PCI_IO_PROTOCOL *PciIo, UINTN Offset, UINT16 Value)
{
  EFI_STATUS Status;
  if (PciIo == NULL) return EFI_INVALID_PARAMETER;
  Bar1LogPciWrite((UINT32)Offset, Value, 16, TRUE, EFI_SUCCESS);
  Status = PciIo->Pci.Write(PciIo, EfiPciIoWidthUint16, Offset, 1, &Value);
  Bar1LogPciWrite((UINT32)Offset, Value, 16, FALSE, Status);
  return Status;
}

STATIC
EFI_STATUS
VerifyConfig32(
  IN CONST CHAR16 *Label,
  IN EFI_PCI_IO_PROTOCOL *PciIo,
  IN UINTN Offset,
  IN UINT32 Mask,
  IN UINT32 Expected
  )
{
  EFI_STATUS Status;
  UINT32 Actual;

  Actual = 0;
  Status = Read32(PciIo, Offset, &Actual);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"VERIFY FAIL: %s offset=0x%03x read=%r expected=%08x mask=%08x\n",
          Label, Offset, Status, Expected, Mask);
    return Status;
  }
  Bar1LogPrint(L"VERIFY %s offset=0x%03x actual=%08x expected=%08x mask=%08x %s\n",
        Label, Offset, Actual, Expected, Mask,
        ((Actual & Mask) == (Expected & Mask)) ? L"PASS" : L"MISMATCH");
  return ((Actual & Mask) == (Expected & Mask)) ? EFI_SUCCESS : EFI_DEVICE_ERROR;
}

#define AMD_TARGET_APERTURE_END \
  (AMD_TARGET_BAR2_BASE + AMD_TARGET_BAR2_SIZE - 1)

STATIC
BOOLEAN
RangesOverlap (
  IN UINT64 ABase,
  IN UINT64 ALength,
  IN UINT64 BBase,
  IN UINT64 BLength
  )
{
  UINT64 AEnd;
  UINT64 BEnd;

  if (ALength == 0 || BLength == 0 ||
      ABase > MAX_UINT64 - (ALength - 1) ||
      BBase > MAX_UINT64 - (BLength - 1)) {
    return FALSE;
  }

  AEnd = ABase + ALength - 1;
  BEnd = BBase + BLength - 1;
  return (ABase <= BEnd && BBase <= AEnd);
}

STATIC
BOOLEAN
IsBlockingMemoryType (
  IN UINT32 Type
  )
{
  //
  // Every UEFI memory-map descriptor represents an occupied or otherwise
  // unavailable physical-address range. The sole exception is
  // EfiMemoryMappedIOPortSpace, which belongs to the separate PCI I/O-port
  // address space and cannot collide with an MMIO BAR.
  //
  return (Type != EfiMemoryMappedIOPortSpace);
}


#define WINDOWS_CONFLICT_RANGE1_BASE  0x00000000DBF00000ULL
#define WINDOWS_CONFLICT_RANGE1_END   0x00000000DEFFFFFFULL
#define WINDOWS_CONFLICT_RANGE2_BASE  0x00000000DF000000ULL
#define WINDOWS_CONFLICT_RANGE2_END   0x00000000DFFFFFFFULL
#define WINDOWS_ROOTPORT7_OLD_MEM_BASE  0x00000000DFD00000ULL
#define WINDOWS_ROOTPORT7_OLD_MEM_END   0x00000000DFFFFFFFULL
#define LINUX_ROOTPORT7_MEM_BASE        0x00000000F7C00000ULL
#define LINUX_ROOTPORT7_MEM_END         0x00000000F7DFFFFFULL
#define LINUX_ROOTPORT7_MEM_REG         0xF7D0F7C0U
#define WINDOWS_ROOTPORT7_OLD_MEM_REG   0xDFF0DFD0U

STATIC
EFI_STATUS
AuditHostRootBridgeWindow (
  IN EFI_HANDLE ImageHandle,
  IN AMD_PCI_RECORD *TargetBridge,
  IN BOOLEAN PostTransaction,
  OUT BOOLEAN *TargetWindowCovered,
  OUT UINT64 *TargetWindowBase,
  OUT UINT64 *TargetWindowEnd
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *RootHandles;
  UINTN RootCount;
  UINTN Index;
  EFI_PCI_ROOT_BRIDGE_IO_PROTOCOL *RootIo;
  UINT32 Id;
  VOID *Resources;
  UINT8 *Cursor;
  UINT16 DescriptorLength;
  UINTN Guard;
  UINTN DescriptorOffset;
  UINT8 DescriptorTag;
  EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *Address;
  BOOLEAN FoundTargetRoot;
  BOOLEAN TargetCovered;
  BOOLEAN TargetRootListTerminated;
  BOOLEAN Conflict;
  BOOLEAN AuditIncomplete;
  BOOLEAN IsTargetRoot;
  BOOLEAN EndFound;
  UINT64 TargetEnd;
  UINT64 TargetLength;
  UINT64 DescriptorBase;
  UINT64 DescriptorEnd;

  RootHandles = NULL;
  RootCount = 0;
  FoundTargetRoot = FALSE;
  TargetCovered = FALSE;
  TargetRootListTerminated = FALSE;
  Conflict = FALSE;
  AuditIncomplete = FALSE;
  if (TargetWindowCovered == NULL ||
      TargetWindowBase == NULL ||
      TargetWindowEnd == NULL) {
    return EFI_INVALID_PARAMETER;
  }
  *TargetWindowCovered = FALSE;
  *TargetWindowBase = 0;
  *TargetWindowEnd = 0;
  TargetEnd = AMD_TARGET_APERTURE_END;
  TargetLength = TargetEnd - AMD_TARGET_BAR0_BASE + 1;

  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  &gEfiPciRootBridgeIoProtocolGuid,
                  NULL,
                  &RootCount,
                  &RootHandles
                  );
  if (EFI_ERROR(Status) || RootCount == 0) {
    Bar1LogPrint (L"RESOURCE AUDIT INCOMPLETE: PCI root-bridge I/O protocol is unavailable; refusing transaction.\n");
    return EFI_NOT_READY;
  }

  //
  // Inspect every root bridge, not just the target's. A different root bridge
  // can already own part of the same host physical address range.
  //
  for (Index = 0; Index < RootCount; Index++) {
    RootIo = NULL;
    Status = gBS->OpenProtocol (
                    RootHandles[Index],
                    &gEfiPciRootBridgeIoProtocolGuid,
                    (VOID **)&RootIo,
                    ImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                    );
    if (EFI_ERROR(Status) || RootIo == NULL) {
      Bar1LogPrint (L"RESOURCE AUDIT INCOMPLETE: cannot open root-bridge resource protocol instance %u.\n", Index);
      AuditIncomplete = TRUE;
      continue;
    }

    IsTargetRoot = FALSE;
    if (RootIo->SegmentNumber == TargetBridge->Segment) {
      Id = 0;
      Status = RootIo->Pci.Read (
                            RootIo,
                            EfiPciWidthUint32,
                            EFI_PCI_ADDRESS (
                              TargetBridge->Bus,
                              TargetBridge->Device,
                              TargetBridge->Function,
                              0
                              ),
                            1,
                            &Id
                            );
      if (!EFI_ERROR(Status) &&
          (UINT16)Id == 0x8086 &&
          (UINT16)(Id >> 16) == 0x340E) {
        IsTargetRoot = TRUE;
        FoundTargetRoot = TRUE;
      }
    }

    Resources = NULL;
    Status = RootIo->Configuration(RootIo, &Resources);
    if (EFI_ERROR(Status) || Resources == NULL) {
      Bar1LogPrint (
        L"RESOURCE AUDIT INCOMPLETE: root bridge segment %u cannot report its allocated resource windows (%r).\n",
        RootIo->SegmentNumber,
        Status
        );
      AuditIncomplete = TRUE;
      gBS->CloseProtocol (
             RootHandles[Index],
             &gEfiPciRootBridgeIoProtocolGuid,
             ImageHandle,
             NULL
             );
      continue;
    }

    //
    // Configuration() returns a driver-owned descriptor buffer. Treat it as
    // read-only and do not free it. The descriptors are in host physical
    // address space; a nonzero translation on the target root is unsupported
    // by this transaction's current bus-address assumptions.
    //
    Cursor = (UINT8 *)Resources;
    EndFound = FALSE;
    DescriptorOffset = 0;
    Bar1LogPrint(
      L"ROOT RESOURCE LIST: segment=%u target=%u buffer=%p firstTag=0x%02x.\n",
      RootIo->SegmentNumber,
      IsTargetRoot,
      Resources,
      *Cursor
      );
    for (Guard = 0; Guard < 256; Guard++) {
      DescriptorTag = *Cursor;
      if (DescriptorTag == ACPI_END_TAG_DESCRIPTOR) {
        EndFound = TRUE;
        if (IsTargetRoot) {
          TargetRootListTerminated = TRUE;
        }
        Bar1LogPrint(
          L"ROOT RESOURCE END TAG: segment=%u offset=0x%lx descriptors=%lu checksum=0x%02x.\n",
          RootIo->SegmentNumber,
          DescriptorOffset,
          Guard,
          Cursor[1]
          );
        break;
      }

      if ((DescriptorTag & 0x80U) != 0) {
        DescriptorLength = (UINT16)(Cursor[1] | ((UINT16)Cursor[2] << 8));
        Bar1LogPrint(
          L"ROOT RESOURCE DESC: segment=%u index=%lu offset=0x%lx large tag=0x%02x length=%u.\n",
          RootIo->SegmentNumber,
          Guard,
          DescriptorOffset,
          DescriptorTag,
          DescriptorLength
          );
        if (DescriptorLength == 0) {
          Bar1LogPrint(
            L"ROOT RESOURCE PARSE ERROR: zero-length large descriptor at segment=%u offset=0x%lx tag=0x%02x.\n",
            RootIo->SegmentNumber,
            DescriptorOffset,
            DescriptorTag
            );
          AuditIncomplete = TRUE;
          break;
        }
        if (DescriptorTag == ACPI_QWORD_ADDRESS_SPACE_DESCRIPTOR) {
          if (DescriptorLength != sizeof(EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR) - 3) {
            Bar1LogPrint(
              L"ROOT RESOURCE PARSE ERROR: QWORD descriptor length=%u expected=%u at segment=%u offset=0x%lx.\n",
              DescriptorLength,
              sizeof(EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR) - 3,
              RootIo->SegmentNumber,
              DescriptorOffset
              );
            AuditIncomplete = TRUE;
            break;
          }

          Address = (EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *)Cursor;
          Bar1LogPrint(
            L"ROOT RESOURCE QWORD: segment=%u type=%u granularity=0x%016Lx min=0x%016Lx max=0x%016Lx translation=0x%016Lx length=0x%016Lx flags=0x%02x.\n",
            RootIo->SegmentNumber,
            Address->ResType,
            Address->AddrSpaceGranularity,
            Address->AddrRangeMin,
            Address->AddrRangeMax,
            Address->AddrTranslationOffset,
            Address->AddrLen,
            Address->SpecificFlag
            );
          if (Address->ResType == ACPI_ADDRESS_SPACE_TYPE_MEM) {
            DescriptorBase = Address->AddrRangeMin;
            DescriptorEnd = Address->AddrRangeMax;
            if (DescriptorBase <= DescriptorEnd) {
              //
              // The Windows reports refer to low-memory resources. Check every
              // host-bridge memory descriptor, not only descriptors overlapping
              // the new >4-GiB GPU aperture.
              //
              if (PostTransaction && !IsTargetRoot &&
                  (RangesOverlap(DescriptorBase, DescriptorEnd - DescriptorBase + 1,
                                 WINDOWS_CONFLICT_RANGE1_BASE,
                                 WINDOWS_CONFLICT_RANGE1_END - WINDOWS_CONFLICT_RANGE1_BASE + 1) ||
                   RangesOverlap(DescriptorBase, DescriptorEnd - DescriptorBase + 1,
                                 WINDOWS_CONFLICT_RANGE2_BASE,
                                 WINDOWS_CONFLICT_RANGE2_END - WINDOWS_CONFLICT_RANGE2_BASE + 1))) {
                Bar1LogPrint(
                  L"WINDOWS-REPORTED RANGE STILL ADVERTISED BY HOST ROOT BRIDGE: segment=%u [0x%016Lx-0x%016Lx].\n",
                  RootIo->SegmentNumber,
                  DescriptorBase,
                  DescriptorEnd
                  );
                Conflict = TRUE;
              }

              if (DescriptorBase <= TargetEnd &&
                  AMD_TARGET_BAR0_BASE <= DescriptorEnd) {
                if (IsTargetRoot) {
                  if (Address->AddrTranslationOffset != 0) {
                    Bar1LogPrint (
                      L"RESOURCE AUDIT INCOMPLETE: target root bridge has nonzero MMIO translation 0x%016Lx for overlapping range [0x%016Lx-0x%016Lx].\n",
                      Address->AddrTranslationOffset,
                      DescriptorBase,
                      DescriptorEnd
                      );
                    AuditIncomplete = TRUE;
                  }

                  if (DescriptorBase <= AMD_TARGET_BAR0_BASE &&
                      DescriptorEnd >= TargetEnd &&
                      Address->AddrSpaceGranularity >= 64 &&
                      (Address->SpecificFlag & EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE) ==
                        EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE &&
                      Address->AddrLen >= TargetLength &&
                      Address->AddrTranslationOffset == 0) {
                    TargetCovered = TRUE;
                    *TargetWindowCovered = TRUE;
                    *TargetWindowBase = DescriptorBase;
                    *TargetWindowEnd = DescriptorEnd;
                  }
                } else {
                  Bar1LogPrint (
                    L"CONFLICT OTHER ROOT BRIDGE WINDOW: segment=%u [0x%016Lx-0x%016Lx] overlaps target aperture [0x%016Lx-0x%016Lx].\n",
                    RootIo->SegmentNumber,
                    DescriptorBase,
                    DescriptorEnd,
                    AMD_TARGET_BAR0_BASE,
                    TargetEnd
                    );
                  Conflict = TRUE;
                }
              }
            }
          } else if (PostTransaction &&
                     Address->ResType == ACPI_ADDRESS_SPACE_TYPE_IO &&
                     Address->AddrRangeMin <= Address->AddrRangeMax &&
                     RangesOverlap(
                       Address->AddrRangeMin,
                       Address->AddrRangeMax - Address->AddrRangeMin + 1,
                       0xD000,
                       0x1000
                       ) &&
                     !IsTargetRoot) {
            Bar1LogPrint(
              L"WINDOWS-REPORTED I/O RANGE STILL ADVERTISED BY OTHER HOST ROOT BRIDGE: segment=%u [0x%Lx-0x%Lx] overlaps D000-DFFF.\n",
              RootIo->SegmentNumber,
              Address->AddrRangeMin,
              Address->AddrRangeMax
              );
            Conflict = TRUE;
          }
        }

        Cursor += 3 + DescriptorLength;
        DescriptorOffset += 3 + DescriptorLength;
      } else {
        DescriptorLength = (UINT16)(DescriptorTag & 0x07U);
        Bar1LogPrint(
          L"ROOT RESOURCE DESC: segment=%u index=%lu offset=0x%lx small tag=0x%02x payloadLength=%u.\n",
          RootIo->SegmentNumber,
          Guard,
          DescriptorOffset,
          DescriptorTag,
          DescriptorLength
          );
        Cursor += 1 + DescriptorLength;
        DescriptorOffset += 1 + DescriptorLength;
      }
    }

    if (!EndFound) {
      Bar1LogPrint (
        L"RESOURCE AUDIT INCOMPLETE: root-bridge descriptor parsing stopped without EndTag; segment=%u offset=0x%lx lastTag=0x%02x descriptors=%u (limit=256).\n",
        RootIo->SegmentNumber,
        DescriptorOffset,
        DescriptorTag,
        Guard
        );
      AuditIncomplete = TRUE;
    }

    gBS->CloseProtocol (
           RootHandles[Index],
           &gEfiPciRootBridgeIoProtocolGuid,
           ImageHandle,
           NULL
           );
  }

  FreePool(RootHandles);

  if (!FoundTargetRoot) {
    Bar1LogPrint (L"RESOURCE AUDIT INCOMPLETE: could not identify the host root bridge containing PCI 00:07.0.\n");
    AuditIncomplete = TRUE;
  } else if (!TargetRootListTerminated) {
    Bar1LogPrint(
      L"RESOURCE AUDIT INCOMPLETE: target root bridge resource list did not reach a valid EndTag; aperture coverage is unknown, not absent.\n"
      );
    AuditIncomplete = TRUE;
  } else if (!TargetCovered) {
    Bar1LogPrint (
      L"BLOCKER ROOT BRIDGE APERTURE: successfully parsed target host-bridge resources do not contain the complete target range [0x%016Lx-0x%016Lx]; programming 00:07.0 alone cannot make this range allocatable.\n",
      AMD_TARGET_BAR0_BASE,
      TargetEnd
      );
    Conflict = TRUE;
  }

  if (AuditIncomplete) {
    return EFI_NOT_READY;
  }

  return Conflict ? EFI_ACCESS_DENIED : EFI_SUCCESS;
}


STATIC
EFI_STATUS
TargetRootBridgeCoversRange (
  IN EFI_HANDLE ImageHandle,
  IN AMD_PCI_RECORD *TargetBridge,
  IN UINT64 RangeBase,
  IN UINT64 RangeEnd,
  OUT BOOLEAN *Covered
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *RootHandles;
  UINTN RootCount;
  UINTN Index;
  EFI_PCI_ROOT_BRIDGE_IO_PROTOCOL *RootIo;
  UINT32 Id;
  VOID *Resources;
  UINT8 *Cursor;
  UINT16 DescriptorLength;
  UINTN Guard;
  EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *Address;
  BOOLEAN FoundTargetRoot;
  BOOLEAN EndFound;
  BOOLEAN OtherRootConflict;
  BOOLEAN IsTargetRoot;
  UINT64 DescriptorBase;
  UINT64 DescriptorEnd;

  if (Covered == NULL || RangeBase > RangeEnd) {
    return EFI_INVALID_PARAMETER;
  }

  *Covered = FALSE;
  FoundTargetRoot = FALSE;
  OtherRootConflict = FALSE;
  RootHandles = NULL;
  RootCount = 0;

  Status = gBS->LocateHandleBuffer(
                  ByProtocol,
                  &gEfiPciRootBridgeIoProtocolGuid,
                  NULL,
                  &RootCount,
                  &RootHandles
                  );
  if (EFI_ERROR(Status) || RootCount == 0) {
    return EFI_NOT_READY;
  }

  for (Index = 0; Index < RootCount; Index++) {
    RootIo = NULL;
    Status = gBS->OpenProtocol(
                    RootHandles[Index],
                    &gEfiPciRootBridgeIoProtocolGuid,
                    (VOID **)&RootIo,
                    ImageHandle,
                    NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL
                    );
    if (EFI_ERROR(Status) || RootIo == NULL) {
      Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: cannot inspect every host root bridge.\n");
      FreePool(RootHandles);
      return EFI_NOT_READY;
    }

    Id = 0;
    if (RootIo->SegmentNumber == TargetBridge->Segment) {
      Status = RootIo->Pci.Read(
                            RootIo,
                            EfiPciWidthUint32,
                            EFI_PCI_ADDRESS(
                              TargetBridge->Bus,
                              TargetBridge->Device,
                              TargetBridge->Function,
                              0
                              ),
                            1,
                            &Id
                            );
    } else {
      Status = EFI_NOT_FOUND;
    }

    IsTargetRoot = (!EFI_ERROR(Status) &&
                    (UINT16)Id == 0x8086 &&
                    (UINT16)(Id >> 16) == 0x340E);
    if (IsTargetRoot) {
      FoundTargetRoot = TRUE;
    }

    Resources = NULL;
    Status = RootIo->Configuration(RootIo, &Resources);
    if (EFI_ERROR(Status) || Resources == NULL) {
      gBS->CloseProtocol(
             RootHandles[Index],
             &gEfiPciRootBridgeIoProtocolGuid,
             ImageHandle,
             NULL
             );
      Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: host root bridge configuration is unreadable.\n");
      FreePool(RootHandles);
      return EFI_NOT_READY;
    }

    Cursor = (UINT8 *)Resources;
    EndFound = FALSE;
    for (Guard = 0; Guard < 256; Guard++) {
      if (*Cursor == ACPI_END_TAG_DESCRIPTOR) {
        EndFound = TRUE;
        break;
      }

      if ((*Cursor & 0x80U) != 0) {
        DescriptorLength = (UINT16)(Cursor[1] | ((UINT16)Cursor[2] << 8));
        if (*Cursor == ACPI_QWORD_ADDRESS_SPACE_DESCRIPTOR) {
          if (DescriptorLength != sizeof(EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR) - 3) {
            break;
          }

          Address = (EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *)Cursor;
          DescriptorBase = Address->AddrRangeMin;
          DescriptorEnd = Address->AddrRangeMax;

          if (Address->ResType == ACPI_ADDRESS_SPACE_TYPE_MEM &&
              DescriptorBase <= DescriptorEnd &&
              RangesOverlap(
                DescriptorBase,
                DescriptorEnd - DescriptorBase + 1,
                RangeBase,
                RangeEnd - RangeBase + 1
                )) {
            if (IsTargetRoot) {
              if (Address->AddrTranslationOffset == 0 &&
                  Address->AddrSpaceGranularity >= 32 &&
                  (Address->SpecificFlag & EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE) !=
                    EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE &&
                  DescriptorBase <= RangeBase &&
                  DescriptorEnd >= RangeEnd &&
                  Address->AddrLen >= RangeEnd - RangeBase + 1) {
                *Covered = TRUE;
              }
            } else {
              Bar1LogPrint(
                L"WINDOWS RANGE REPAIR SKIPPED: another host root bridge (segment %u) already advertises memory [0x%016Lx-0x%016Lx] overlapping F7C00000-F7DFFFFF.\n",
                RootIo->SegmentNumber,
                DescriptorBase,
                DescriptorEnd
                );
              OtherRootConflict = TRUE;
            }
          }

          if (Address->ResType == ACPI_ADDRESS_SPACE_TYPE_IO &&
              DescriptorBase <= DescriptorEnd &&
              RangesOverlap(
                DescriptorBase,
                DescriptorEnd - DescriptorBase + 1,
                0xD000,
                0x1000
                ) &&
              !IsTargetRoot) {
            Bar1LogPrint(
              L"WINDOWS I/O RANGE COLLISION: another host root bridge (segment %u) advertises I/O [0x%Lx-0x%Lx] overlapping D000-DFFF.\n",
              RootIo->SegmentNumber,
              DescriptorBase,
              DescriptorEnd
              );
            OtherRootConflict = TRUE;
          }
        }

        Cursor += 3 + DescriptorLength;
      } else {
        Cursor += 1 + (*Cursor & 0x07U);
      }
    }

    gBS->CloseProtocol(
           RootHandles[Index],
           &gEfiPciRootBridgeIoProtocolGuid,
           ImageHandle,
           NULL
           );

    if (!EndFound) {
      Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: malformed or unterminated root-bridge descriptor list.\n");
      FreePool(RootHandles);
      return EFI_COMPROMISED_DATA;
    }
  }

  FreePool(RootHandles);

  if (!FoundTargetRoot) {
    return EFI_NOT_FOUND;
  }
  if (OtherRootConflict) {
    return EFI_ACCESS_DENIED;
  }
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
TryRepairRootPort7MemoryWindow (
  IN EFI_HANDLE ImageHandle,
  IN AMD_PCI_RECORD *Records,
  IN UINTN Count,
  IN UINTN TargetGpuIndex,
  IN UINTN TargetBridgeIndex,
  OUT UINT32 *OriginalWindow,
  OUT BOOLEAN *Changed
  )
{
  EFI_STATUS Status;
  UINT32 CurrentWindow;
  UINT32 BusNumbers;
  UINT8 Secondary;
  UINT8 Subordinate;
  BOOLEAN ParentCoversLinuxRange;
  BOOLEAN AlreadyLinuxWindow;
  UINTN Index;
  UINTN Bar;
  UINTN BarCount;
  UINT32 RawBar;
  BOOLEAN SkipBar;
  UINT64 BarBase;
  UINT64 BarLength;
  UINT64 BarEnd;
  UINT64 Supports;
  VOID *Resources;
  EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *Address;
  UINT32 OtherWindow;
  UINT32 OtherPrefWindow;
  UINT32 OtherPrefBaseUpper;
  UINT32 OtherPrefLimitUpper;
  UINT8 OtherPrefBaseType;
  UINT8 OtherPrefLimitType;
  BOOLEAN OtherPref64;
  UINT64 OtherPrefBase;
  UINT64 OtherPrefEnd;
  UINT64 OtherBase;
  UINT64 OtherEnd;
  UINTN MapSize;
  EFI_MEMORY_DESCRIPTOR *Map;
  UINTN MapKey;
  UINTN DescSize;
  UINT32 DescVersion;
  UINTN Offset;
  EFI_MEMORY_DESCRIPTOR *Desc;
  UINT64 DescEnd;

  if (OriginalWindow == NULL || Changed == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  *OriginalWindow = 0;
  *Changed = FALSE;

  Status = Read32(Records[TargetBridgeIndex].PciIo, 0x20, &CurrentWindow);
  if (EFI_ERROR(Status)) {
    return Status;
  }
  *OriginalWindow = CurrentWindow;

  AlreadyLinuxWindow = (CurrentWindow == LINUX_ROOTPORT7_MEM_REG);

  if (!AlreadyLinuxWindow && CurrentWindow != WINDOWS_ROOTPORT7_OLD_MEM_REG) {
    UINT64 CurrentBase;
    UINT64 CurrentEnd;

    CurrentBase = ((UINT64)(CurrentWindow & 0x0000FFF0U)) << 16;
    CurrentEnd = (((UINT64)((CurrentWindow >> 16) & 0x0000FFF0U)) << 16) | 0xFFFFFULL;
    if (CurrentBase <= CurrentEnd &&
        CurrentBase <= WINDOWS_CONFLICT_RANGE2_END &&
        WINDOWS_CONFLICT_RANGE2_BASE <= CurrentEnd) {
      Bar1LogPrint(
        L"Windows-reported low-memory range is still programmed in Root Port 7 (0x%08x => 0x%08Lx-0x%08Lx); no safe known replacement pattern matches, so it will not be guessed.\n",
        CurrentWindow,
        CurrentBase,
        CurrentEnd
        );
    }
    return EFI_SUCCESS;
  }

  //
  // We only repair the exact Windows-reported DFD00000-DFFFFFFF encoding.
  // The replacement is Linux's observed 2-MiB non-prefetchable window.
  //
  Status = Read32(Records[TargetBridgeIndex].PciIo, PCI_CFG_BUS_NUMBERS, &BusNumbers);
  if (EFI_ERROR(Status)) {
    return Status;
  }
  Secondary = (UINT8)((BusNumbers >> 8) & 0xFF);
  Subordinate = (UINT8)((BusNumbers >> 16) & 0xFF);

  Status = TargetRootBridgeCoversRange(
             ImageHandle,
             &Records[TargetBridgeIndex],
             LINUX_ROOTPORT7_MEM_BASE,
             LINUX_ROOTPORT7_MEM_END,
             &ParentCoversLinuxRange
             );
  if (EFI_ERROR(Status) || !ParentCoversLinuxRange) {
    Bar1LogPrint(
      L"WINDOWS RANGE REPAIR SKIPPED: host root bridge does not prove coverage of Linux Root Port 7 range F7C00000-F7DFFFFF.\n"
      );
    return EFI_SUCCESS;
  }

  //
  // Every non-prefetchable BAR behind 00:07.0 must remain fully inside the
  // replacement 2-MiB window. No BAR belonging to another branch may occupy
  // that range.
  //
  for (Index = 0; Index < Count; Index++) {
    if (Records[Index].PciIo == NULL) {
      continue;
    }

    if (Records[Index].HeaderType == PCI_HEADER_TYPE_BRIDGE) {
      BarCount = 2;
    } else if (Records[Index].HeaderType == 0) {
      BarCount = 6;
    } else {
      continue;
    }

    SkipBar = FALSE;
    for (Bar = 0; Bar < BarCount; Bar++) {
      if (SkipBar) {
        SkipBar = FALSE;
        continue;
      }

      if (EFI_ERROR(Read32(Records[Index].PciIo, 0x10 + (Bar * 4), &RawBar))) {
        Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: unable to inspect BARs for 32-bit memory-window validation.\n");
        return EFI_SUCCESS;
      }

      if ((RawBar & 1U) == 0 &&
          RawBar != 0 &&
          RawBar != 0xFFFFFFFFU &&
          ((RawBar >> 1) & 0x3U) == 2U) {
        SkipBar = TRUE;
      }

      Resources = NULL;
      Supports = 0;
      Status = Records[Index].PciIo->GetBarAttributes(
                                      Records[Index].PciIo,
                                      (UINT8)Bar,
                                      &Supports,
                                      &Resources
                                      );
      if (Status == EFI_UNSUPPORTED) {
        if (RawBar != 0 && RawBar != 0xFFFFFFFFU && (RawBar & 1U) == 0) {
          Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: programmed BAR%u at %04x:%02x:%02x.%x cannot be inventoried.\n",
                       Bar, Records[Index].Segment, Records[Index].Bus,
                       Records[Index].Device, Records[Index].Function);
          return EFI_SUCCESS;
        }
        continue;
      }
      if (EFI_ERROR(Status) || Resources == NULL) {
        Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: incomplete BAR inventory prevents a safe move.\n");
        if (Resources != NULL) {
          FreePool(Resources);
        }
        return EFI_SUCCESS;
      }

      Address = (EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *)Resources;
      if (Address->Desc != ACPI_ADDRESS_SPACE_DESCRIPTOR ||
          Address->Len < sizeof(EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR) - 3) {
        FreePool(Resources);
        Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: malformed BAR resource descriptor.\n");
        return EFI_SUCCESS;
      }

      if (Address->ResType == ACPI_ADDRESS_SPACE_TYPE_MEM) {
        if (Address->AddrLen == 0 ||
            Address->AddrRangeMin > MAX_UINT64 - (Address->AddrLen - 1)) {
          FreePool(Resources);
          Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: invalid memory BAR%u range at %04x:%02x:%02x.%x.\n",
                       Bar, Records[Index].Segment, Records[Index].Bus,
                       Records[Index].Device, Records[Index].Function);
          return EFI_SUCCESS;
        }
        BarBase = Address->AddrRangeMin;
        BarLength = Address->AddrLen;
        BarEnd = BarBase + BarLength - 1;

        if (Index == TargetGpuIndex) {
          // The RX 570 BAR0/BAR2 are prefetchable and do not use this window.
        } else if (Records[Index].Segment == Records[TargetBridgeIndex].Segment &&
                   Records[Index].Bus >= Secondary &&
                   Records[Index].Bus <= Subordinate) {
          if ((Address->SpecificFlag & EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE) !=
                EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE &&
              (BarBase < LINUX_ROOTPORT7_MEM_BASE || BarEnd > LINUX_ROOTPORT7_MEM_END)) {
            FreePool(Resources);
            Bar1LogPrint(
              L"WINDOWS RANGE REPAIR SKIPPED: downstream non-prefetchable BAR%u at %04x:%02x:%02x.%x lies outside Linux window F7C00000-F7DFFFFF.\n",
              Bar,
              Records[Index].Segment,
              Records[Index].Bus,
              Records[Index].Device,
              Records[Index].Function
              );
            return EFI_SUCCESS;
          }
        } else if (RangesOverlap(
                     BarBase,
                     BarLength,
                     LINUX_ROOTPORT7_MEM_BASE,
                     LINUX_ROOTPORT7_MEM_END - LINUX_ROOTPORT7_MEM_BASE + 1
                     )) {
          FreePool(Resources);
          Bar1LogPrint(
            L"WINDOWS RANGE REPAIR SKIPPED: unrelated PCI BAR at %04x:%02x:%02x.%x already occupies Linux window F7C00000-F7DFFFFF.\n",
            Records[Index].Segment,
            Records[Index].Bus,
            Records[Index].Device,
            Records[Index].Function
            );
          return EFI_SUCCESS;
        }
      }

      FreePool(Resources);
    }
  }

  //
  // Do not collide with a different downstream PCI bridge's forwarding
  // window. The host root bridge was checked separately above.
  //
  for (Index = 0; Index < Count; Index++) {
    if (Records[Index].PciIo == NULL ||
        Records[Index].HeaderType != PCI_HEADER_TYPE_BRIDGE ||
        Index == TargetBridgeIndex) {
      continue;
    }

    if (EFI_ERROR(Read32(Records[Index].PciIo, 0x20, &OtherWindow))) {
      Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: unable to inspect sibling bridge memory windows.\n");
      return EFI_SUCCESS;
    }

    OtherBase = ((UINT64)(OtherWindow & 0x0000FFF0U)) << 16;
    OtherEnd = (((UINT64)((OtherWindow >> 16) & 0x0000FFF0U)) << 16) | 0xFFFFFULL;
    if (OtherBase <= OtherEnd &&
        RangesOverlap(
          OtherBase,
          OtherEnd - OtherBase + 1,
          LINUX_ROOTPORT7_MEM_BASE,
          LINUX_ROOTPORT7_MEM_END - LINUX_ROOTPORT7_MEM_BASE + 1
          )) {
      Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: another PCI bridge overlaps Linux memory window F7C00000-F7DFFFFF.\n");
      return EFI_SUCCESS;
    }

    if (EFI_ERROR(Read32(Records[Index].PciIo, 0x24, &OtherPrefWindow))) {
      Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: unable to inspect sibling bridge prefetch windows.\n");
      return EFI_SUCCESS;
    }

    OtherPrefBaseType = (UINT8)(OtherPrefWindow & 0x0F);
    OtherPrefLimitType = (UINT8)((OtherPrefWindow >> 16) & 0x0F);
    OtherPref64 = (OtherPrefBaseType == 1 && OtherPrefLimitType == 1);
    if ((!OtherPref64 && (OtherPrefBaseType != 0 || OtherPrefLimitType != 0))) {
      continue;
    }

    OtherPrefBase = ((UINT64)(OtherPrefWindow & 0x0000FFF0U)) << 16;
    OtherPrefEnd = (((UINT64)((OtherPrefWindow >> 16) & 0x0000FFF0U)) << 16) | 0xFFFFFULL;
    if (OtherPref64) {
      if (EFI_ERROR(Read32(Records[Index].PciIo, 0x28, &OtherPrefBaseUpper)) ||
          EFI_ERROR(Read32(Records[Index].PciIo, 0x2C, &OtherPrefLimitUpper))) {
        Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: sibling 64-bit prefetch window is unreadable.\n");
        return EFI_SUCCESS;
      }
      OtherPrefBase |= ((UINT64)OtherPrefBaseUpper << 32);
      OtherPrefEnd |= ((UINT64)OtherPrefLimitUpper << 32);
    }

    if (OtherPrefBase <= OtherPrefEnd &&
        RangesOverlap(
          OtherPrefBase,
          OtherPrefEnd - OtherPrefBase + 1,
          LINUX_ROOTPORT7_MEM_BASE,
          LINUX_ROOTPORT7_MEM_END - LINUX_ROOTPORT7_MEM_BASE + 1
          )) {
      Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: another PCI bridge prefetch window overlaps Linux memory range F7C00000-F7DFFFFF.\n");
      return EFI_SUCCESS;
    }
  }

  //
  // Existing RAM, firmware allocations, and reserved areas must not occupy
  // the replacement range. An EfiMemoryMappedIO descriptor is acceptable
  // only because the target root bridge resource window above covers it.
  //
  Map = NULL;
  MapSize = 0;
  DescSize = 0;
  Status = gBS->GetMemoryMap(&MapSize, NULL, &MapKey, &DescSize, &DescVersion);
  if (Status != EFI_BUFFER_TOO_SMALL || DescSize < sizeof(EFI_MEMORY_DESCRIPTOR)) {
    Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: UEFI memory map is unavailable.\n");
    return EFI_SUCCESS;
  }
  MapSize += DescSize * 8;
  Status = gBS->AllocatePool(EfiLoaderData, (UINTN)MapSize, (VOID **)&Map);
  if (EFI_ERROR(Status) || Map == NULL) {
    Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: cannot allocate UEFI memory-map snapshot.\n");
    return EFI_SUCCESS;
  }
  {
    UINTN ActualMapSize = (UINTN)MapSize;
    Status = gBS->GetMemoryMap(&ActualMapSize, Map, &MapKey, &DescSize, &DescVersion);
    if (EFI_ERROR(Status)) {
      gBS->FreePool(Map);
      Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: cannot read UEFI memory map.\n");
      return EFI_SUCCESS;
    }
    for (Offset = 0; Offset + DescSize <= ActualMapSize; Offset += DescSize) {
      Desc = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)Map + Offset);
      if (Desc->Type == EfiMemoryMappedIOPortSpace ||
          Desc->NumberOfPages == 0 ||
          Desc->NumberOfPages > (MAX_UINT64 / EFI_PAGE_SIZE) ||
          Desc->PhysicalStart > MAX_UINT64 - ((UINT64)Desc->NumberOfPages * EFI_PAGE_SIZE - 1)) {
        continue;
      }
      DescEnd = Desc->PhysicalStart + ((UINT64)Desc->NumberOfPages * EFI_PAGE_SIZE) - 1;
      if (RangesOverlap(
            Desc->PhysicalStart,
            DescEnd - Desc->PhysicalStart + 1,
            LINUX_ROOTPORT7_MEM_BASE,
            LINUX_ROOTPORT7_MEM_END - LINUX_ROOTPORT7_MEM_BASE + 1
            )) {
        if (Desc->Type == EfiMemoryMappedIO &&
            ParentCoversLinuxRange &&
            Desc->PhysicalStart <= LINUX_ROOTPORT7_MEM_BASE &&
            DescEnd >= LINUX_ROOTPORT7_MEM_END) {
          continue;
        }

        gBS->FreePool(Map);
        Bar1LogPrint(L"WINDOWS RANGE REPAIR SKIPPED: UEFI memory descriptor type=%u occupies or partially overlaps Linux window F7C00000-F7DFFFFF.\n", Desc->Type);
        return EFI_SUCCESS;
      }
    }
  }
  gBS->FreePool(Map);

  if (AlreadyLinuxWindow) {
    Bar1LogPrint(L"Root Port 7 F7C00000-F7DFFFFF window passed BAR, bridge, root-bridge, and UEFI memory collision checks; no rewrite needed.\n");
    return EFI_SUCCESS;
  }

  Status = Write32(
             Records[TargetBridgeIndex].PciIo,
             0x20,
             LINUX_ROOTPORT7_MEM_REG
             );
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"WINDOWS RANGE REPAIR FAILED: could not write Linux memory window (%r).\n", Status);
    return Status;
  }
  *Changed = TRUE;

  Status = Read32(Records[TargetBridgeIndex].PciIo, 0x20, &OtherWindow);
  if (EFI_ERROR(Status) || OtherWindow != LINUX_ROOTPORT7_MEM_REG) {
    Bar1LogPrint(L"WINDOWS RANGE REPAIR FAILED: memory window readback=%08x expected=%08x.\n", OtherWindow, LINUX_ROOTPORT7_MEM_REG);
    return EFI_DEVICE_ERROR;
  }

  Bar1LogPrint(L"WINDOWS RANGE REPAIR APPLIED: Root Port 7 non-prefetchable window moved from DFD00000-DFFFFFFF to Linux's F7C00000-F7DFFFFF.\n");
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
AuditTargetApertureConflicts (
  IN EFI_HANDLE ImageHandle,
  IN AMD_PCI_RECORD *Records,
  IN UINTN Count,
  IN UINTN TargetGpuIndex,
  IN UINTN TargetBridgeIndex,
  IN BOOLEAN PostTransaction
  )
{
  EFI_STATUS Status;
  EFI_MEMORY_DESCRIPTOR *Map;
  EFI_MEMORY_DESCRIPTOR *Desc;
  UINTN MapSize;
  UINTN MapKey;
  UINTN DescSize;
  UINT32 DescVersion;
  UINTN Offset;
  UINTN Index;
  UINTN Bar;
  UINTN BarCount;
  UINT32 RawBar;
  BOOLEAN SkipBar;
  UINT64 BarBase;
  UINT64 BarLength;
  UINT64 Supports;
  VOID *Resources;
  EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *Address;
  UINT32 Window;
  UINT32 UpperBase;
  UINT32 UpperLimit;
  UINT64 WindowBase;
  UINT64 WindowLimit;
  UINT64 TargetLength;
  UINT64 DescBase;
  UINT64 DescLength;
  UINT64 TargetRootWindowBase;
  UINT64 TargetRootWindowEnd;
  BOOLEAN Conflict;
  BOOLEAN AuditIncomplete;
  BOOLEAN TargetRootWindowCovered;
  BOOLEAN Is64Bit;
  UINT8 BaseType;
  UINT8 LimitType;
  UINT32 TargetBusNumbers;
  UINT32 TargetIoWindow;
  UINT32 IoWindow;
  UINT32 IoUpper;
  UINT8 IoBaseType;
  UINT8 IoLimitType;
  BOOLEAN Io32Bit;
  UINT64 IoBase;
  UINT64 IoEnd;
  UINT8 TargetSecondaryBus;
  UINT8 TargetSubordinateBus;
  BOOLEAN TargetBusRangeValid;
  BOOLEAN IsTargetDescendant;

  Conflict = FALSE;
  AuditIncomplete = FALSE;
  TargetBusRangeValid = FALSE;
  TargetLength = AMD_TARGET_APERTURE_END - AMD_TARGET_BAR0_BASE + 1;

  if (PostTransaction) {
    Status = Read32(Records[TargetBridgeIndex].PciIo, PCI_CFG_BUS_NUMBERS, &TargetBusNumbers);
    if (EFI_ERROR(Status)) {
      Bar1LogPrint(L"POST-AUDIT INCOMPLETE: cannot reread Root Port 7 bus-number range.\n");
      AuditIncomplete = TRUE;
    } else {
      TargetSecondaryBus = (UINT8)((TargetBusNumbers >> 8) & 0xFF);
      TargetSubordinateBus = (UINT8)((TargetBusNumbers >> 16) & 0xFF);
      TargetBusRangeValid = (TargetSecondaryBus <= TargetSubordinateBus);
      if (!TargetBusRangeValid) {
        Bar1LogPrint(L"POST-AUDIT ROOT PORT BUS RANGE INVALID: %08x.\n", TargetBusNumbers);
        AuditIncomplete = TRUE;
      }
    }
  }

  TargetRootWindowCovered = FALSE;
  TargetRootWindowBase = 0;
  TargetRootWindowEnd = 0;
  Status = AuditHostRootBridgeWindow (
             ImageHandle,
             &Records[TargetBridgeIndex],
             PostTransaction,
             &TargetRootWindowCovered,
             &TargetRootWindowBase,
             &TargetRootWindowEnd
             );
  if (Status == EFI_ACCESS_DENIED) {
    Conflict = TRUE;
  } else if (EFI_ERROR(Status)) {
    AuditIncomplete = TRUE;
  }

  if (PostTransaction) {
    UINT32 GpuBar0Low;
    UINT32 GpuBar0High;
    UINT32 GpuBar2Low;
    UINT32 GpuBar2High;
    UINT32 RebarControl;
    UINT32 RebarCapability;
    UINTN RebarCapabilityOffset;
    UINT32 PrefLow;
    UINT32 PrefBaseHigh;
    UINT32 PrefLimitHigh;
    UINT32 PortMemoryWindow;
    UINT64 PortMemoryBase;
    UINT64 PortMemoryEnd;

    Status = FindRebarBar0(
               Records[TargetGpuIndex].PciIo,
               &RebarCapability,
               &RebarControl,
               &RebarCapabilityOffset
               );
    if (EFI_ERROR(Status) ||
        EFI_ERROR(Read32(Records[TargetGpuIndex].PciIo, PCI_CFG_BAR0, &GpuBar0Low)) ||
        EFI_ERROR(Read32(Records[TargetGpuIndex].PciIo, PCI_CFG_BAR0 + 4, &GpuBar0High)) ||
        EFI_ERROR(Read32(Records[TargetGpuIndex].PciIo, 0x18, &GpuBar2Low)) ||
        EFI_ERROR(Read32(Records[TargetGpuIndex].PciIo, 0x1C, &GpuBar2High))) {
      Bar1LogPrint(L"POST-AUDIT INCOMPLETE: could not reread RX 570 BAR/ReBAR registers (%r).\n", Status);
      AuditIncomplete = TRUE;
    } else if (GpuBar0Low != 0x0000000CU ||
               GpuBar0High != (UINT32)(AMD_TARGET_BAR0_BASE >> 32) ||
               GpuBar2Low != ((UINT32)(AMD_TARGET_BAR2_BASE & 0xFFFFFFF0ULL) | 0x0CU) ||
               GpuBar2High != (UINT32)(AMD_TARGET_BAR2_BASE >> 32) ||
               ((RebarControl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK) != REBAR_4G_SIZE_INDEX) {
      Bar1LogPrint(
        L"POST-AUDIT GPU MISMATCH: BAR0=%08x:%08x BAR2=%08x:%08x ReBAR=%08x.\n",
        GpuBar0High, GpuBar0Low, GpuBar2High, GpuBar2Low, RebarControl
        );
      Conflict = TRUE;
    }

    if (EFI_ERROR(Read32(Records[TargetBridgeIndex].PciIo, PCI_CFG_PREF_WINDOW, &PrefLow)) ||
        EFI_ERROR(Read32(Records[TargetBridgeIndex].PciIo, PCI_CFG_PREF_BASE_UPPER, &PrefBaseHigh)) ||
        EFI_ERROR(Read32(Records[TargetBridgeIndex].PciIo, PCI_CFG_PREF_LIMIT_UPPER, &PrefLimitHigh))) {
      Bar1LogPrint(L"POST-AUDIT INCOMPLETE: could not reread Root Port 7 prefetch registers.\n");
      AuditIncomplete = TRUE;
    } else if ((PrefLow & 0xFFF1FFF1U) != AMD_TARGET_PREF_LOW ||
               PrefBaseHigh != AMD_TARGET_PREF_BASE_HI ||
               PrefLimitHigh != AMD_TARGET_PREF_LIMIT_HI) {
      Bar1LogPrint(
        L"POST-AUDIT ROOT PORT MISMATCH: prefetch=%08x upperBase=%08x upperLimit=%08x.\n",
        PrefLow, PrefBaseHigh, PrefLimitHigh
        );
      Conflict = TRUE;
    }

    if (EFI_ERROR(Read32(Records[TargetBridgeIndex].PciIo, 0x20, &PortMemoryWindow))) {
      Bar1LogPrint(L"POST-AUDIT INCOMPLETE: cannot reread Root Port 7 non-prefetchable memory window.\n");
      AuditIncomplete = TRUE;
    } else {
      PortMemoryBase = ((UINT64)(PortMemoryWindow & 0x0000FFF0U)) << 16;
      PortMemoryEnd = (((UINT64)((PortMemoryWindow >> 16) & 0x0000FFF0U)) << 16) | 0xFFFFFULL;
      if (PortMemoryBase <= PortMemoryEnd &&
          (RangesOverlap(PortMemoryBase, PortMemoryEnd - PortMemoryBase + 1,
                         WINDOWS_CONFLICT_RANGE1_BASE,
                         WINDOWS_CONFLICT_RANGE1_END - WINDOWS_CONFLICT_RANGE1_BASE + 1) ||
           RangesOverlap(PortMemoryBase, PortMemoryEnd - PortMemoryBase + 1,
                         WINDOWS_CONFLICT_RANGE2_BASE,
                         WINDOWS_CONFLICT_RANGE2_END - WINDOWS_CONFLICT_RANGE2_BASE + 1))) {
        Bar1LogPrint(
          L"WINDOWS-REPORTED RANGE STILL CLAIMED: Root Port 7 non-prefetchable window 0x%016Lx-0x%016Lx (register 0x%08x).\n",
          PortMemoryBase, PortMemoryEnd, PortMemoryWindow
          );
        Conflict = TRUE;
      } else if (PortMemoryWindow != LINUX_ROOTPORT7_MEM_REG) {
        Bar1LogPrint(
          L"POST-AUDIT ROOT PORT 7 NON-PREFETCH WINDOW MISMATCH: register=0x%08x decoded=0x%016Lx-0x%016Lx; expected Linux range F7C00000-F7DFFFFF (0x%08x).\n",
          PortMemoryWindow,
          PortMemoryBase,
          PortMemoryEnd,
          LINUX_ROOTPORT7_MEM_REG
          );
        Conflict = TRUE;
      }

      if (EFI_ERROR(Read32(Records[TargetBridgeIndex].PciIo, 0x1C, &TargetIoWindow))) {
        Bar1LogPrint(L"POST-AUDIT INCOMPLETE: cannot reread Root Port 7 I/O window.\n");
        AuditIncomplete = TRUE;
      } else {
        IoBaseType = (UINT8)(TargetIoWindow & 0x0F);
        IoLimitType = (UINT8)((TargetIoWindow >> 16) & 0x0F);
        Io32Bit = (IoBaseType == 1 && IoLimitType == 1);
        IoBase = ((UINT64)(TargetIoWindow & 0x000000F0U)) << 8;
        IoEnd = (((UINT64)((TargetIoWindow >> 8) & 0x000000F0U)) << 8) | 0xFFFULL;
        if (Io32Bit) {
          if (EFI_ERROR(Read32(Records[TargetBridgeIndex].PciIo, 0x30, &IoUpper))) {
            Bar1LogPrint(L"POST-AUDIT INCOMPLETE: cannot reread Root Port 7 upper I/O window.\n");
            AuditIncomplete = TRUE;
          } else {
            IoBase |= ((UINT64)(IoUpper & 0xFFFFU) << 16);
            IoEnd |= ((UINT64)(IoUpper >> 16) << 16);
          }
        }
        if ((IoBaseType != 0 || IoLimitType != 0) && !Io32Bit) {
          Bar1LogPrint(L"POST-AUDIT ROOT PORT 7 I/O WINDOW TYPE INVALID: 0x%08x.\n", TargetIoWindow);
          Conflict = TRUE;
        } else if (IoBase != 0xD000ULL || IoEnd != 0xDFFFULL) {
          Bar1LogPrint(
            L"POST-AUDIT ROOT PORT 7 I/O WINDOW MISMATCH: register=0x%08x decoded=0x%Lx-0x%Lx; expected D000-DFFF.\n",
            TargetIoWindow,
            IoBase,
            IoEnd
            );
          Conflict = TRUE;
        }
      }
    }
  }

  //
  // Inventory every enumerated PCI function's assigned memory BARs. GetBarAttributes
  // returns the current host-address base and length without probing BARs by
  // writing all ones, so this audit is read-only.
  //
  for (Index = 0; Index < Count; Index++) {
    if (Records[Index].PciIo == NULL) {
      continue;
    }

    //
    // PCI I/O's GetBarAttributes() describes its cached pre-enumeration BAR
    // map. Our transaction intentionally bypasses that cache for this one
    // endpoint, so after programming validate the RX 570 directly above and
    // exclude its cached descriptors from the global overlap scan.
    //
    if (PostTransaction && Index == TargetGpuIndex) {
      continue;
    }

    if (Records[Index].HeaderType == PCI_HEADER_TYPE_BRIDGE) {
      BarCount = 2;
    } else if (Records[Index].HeaderType == 0) {
      BarCount = 6;
    } else {
      continue;
    }

    SkipBar = FALSE;
    for (Bar = 0; Bar < BarCount; Bar++) {
      if (SkipBar) {
        SkipBar = FALSE;
        continue;
      }

      Resources = NULL;
      Supports = 0;
      if (EFI_ERROR(Read32(Records[Index].PciIo, 0x10 + (Bar * 4), &RawBar))) {
        Bar1LogPrint (
          L"RESOURCE AUDIT INCOMPLETE: cannot read PCI BAR register %u at %04x:%02x:%02x.%x; refusing transaction.\n",
          Bar,
          Records[Index].Segment,
          Records[Index].Bus,
          Records[Index].Device,
          Records[Index].Function
          );
        AuditIncomplete = TRUE;
        continue;
      }

      if ((RawBar & 1U) == 0 &&
          RawBar != 0 &&
          RawBar != 0xFFFFFFFFU &&
          ((RawBar >> 1) & 0x3U) == 2U) {
        SkipBar = TRUE;
      }

      Status = Records[Index].PciIo->GetBarAttributes (
                                      Records[Index].PciIo,
                                      (UINT8)Bar,
                                      &Supports,
                                      &Resources
                                      );
      if (Status == EFI_UNSUPPORTED) {
        UINT32 RawBarUpper;
        UINT32 BarType;
        RawBarUpper = 0;
        BarType = ((RawBar & 1U) != 0) ? 1U : ((RawBar >> 1) & 0x3U);
        if ((RawBar & 1U) == 0 && RawBar != 0 &&
            RawBar != 0xFFFFFFFFU && BarType == PCI_BAR_MEM_TYPE_64) {
          EFI_STATUS UpperStatus;
          UpperStatus = Read32(
                          Records[Index].PciIo,
                          0x10 + ((Bar + 1) * 4),
                          &RawBarUpper
                          );
          Bar1LogPrint(
            L"BAR INVENTORY DIAGNOSTIC: %04x:%02x:%02x.%x BAR%u rawLow=0x%08x rawHigh=0x%08x upperRead=%r type=64-bit-memory GetBarAttributes=%r supports=0x%lx resources=%p.\n",
            Records[Index].Segment,
            Records[Index].Bus,
            Records[Index].Device,
            Records[Index].Function,
            Bar,
            RawBar,
            RawBarUpper,
            UpperStatus,
            Status,
            Supports,
            Resources
            );
        } else {
          Bar1LogPrint(
            L"BAR INVENTORY DIAGNOSTIC: %04x:%02x:%02x.%x BAR%u raw=0x%08x type=%u GetBarAttributes=%r supports=0x%lx resources=%p.\n",
            Records[Index].Segment,
            Records[Index].Bus,
            Records[Index].Device,
            Records[Index].Function,
            Bar,
            RawBar,
            BarType,
            Status,
            Supports,
            Resources
            );
        }
        //
        // Unsupported is normal for an absent BAR. It is not safe to treat
        // a nonzero memory BAR as absent: that would make the global scan
        // incomplete and could hide the exact allocation conflict we seek.
        //
        if (RawBar != 0 && RawBar != 0xFFFFFFFFU &&
            (((RawBar & 1U) == 0) || PostTransaction)) {
          Bar1LogPrint (
            L"RESOURCE AUDIT INCOMPLETE: programmed PCI BAR%u at %04x:%02x:%02x.%x (0x%08x) cannot be described by GetBarAttributes; refusing transaction/audit.\n",
            Bar,
            Records[Index].Segment,
            Records[Index].Bus,
            Records[Index].Device,
            Records[Index].Function,
            RawBar
            );
          AuditIncomplete = TRUE;
        }
        continue;
      }

      if (EFI_ERROR(Status) || Resources == NULL) {
        Bar1LogPrint (
          L"RESOURCE AUDIT INCOMPLETE: cannot inspect PCI BAR %u at %04x:%02x:%02x.%x (%r); refusing transaction.\n",
          Bar,
          Records[Index].Segment,
          Records[Index].Bus,
          Records[Index].Device,
          Records[Index].Function,
          Status
          );
        AuditIncomplete = TRUE;
        if (Resources != NULL) {
          FreePool(Resources);
        }
        continue;
      }

      Address = (EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR *)Resources;
      if (Address->Desc != ACPI_ADDRESS_SPACE_DESCRIPTOR ||
          Address->Len < sizeof(EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR) - 3) {
        Bar1LogPrint (
          L"RESOURCE AUDIT INCOMPLETE: malformed BAR resource descriptor at %04x:%02x:%02x.%x BAR%u; refusing transaction.\n",
          Records[Index].Segment,
          Records[Index].Bus,
          Records[Index].Device,
          Records[Index].Function,
          Bar
          );
        AuditIncomplete = TRUE;
      } else if (Address->ResType == ACPI_ADDRESS_SPACE_TYPE_MEM) {
        BarBase = Address->AddrRangeMin;
        BarLength = Address->AddrLen;
        if (BarLength == 0 ||
            BarBase > MAX_UINT64 - (BarLength - 1)) {
          Bar1LogPrint (
            L"RESOURCE AUDIT INCOMPLETE: invalid memory BAR range at %04x:%02x:%02x.%x BAR%u; refusing transaction.\n",
            Records[Index].Segment,
            Records[Index].Bus,
            Records[Index].Device,
            Records[Index].Function,
            Bar
            );
          AuditIncomplete = TRUE;
            } else {
          IsTargetDescendant = (TargetBusRangeValid &&
                                Records[Index].Segment == Records[TargetBridgeIndex].Segment &&
                                Records[Index].Bus >= TargetSecondaryBus &&
                                Records[Index].Bus <= TargetSubordinateBus);

          if (PostTransaction && IsTargetDescendant &&
              ((Address->SpecificFlag & EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE) == EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE)) {
            if (BarBase < AMD_TARGET_BAR0_BASE ||
                BarBase + BarLength - 1 > AMD_TARGET_APERTURE_END) {
              Bar1LogPrint(
                L"POST-AUDIT CHILD PREFETCH BAR OUTSIDE ROOT PORT 7 WINDOW: %04x:%02x:%02x.%x BAR%u [0x%016Lx-0x%016Lx].\n",
                Records[Index].Segment,
                Records[Index].Bus,
                Records[Index].Device,
                Records[Index].Function,
                Bar,
                BarBase,
                BarBase + BarLength - 1
                );
              Conflict = TRUE;
            }
          } else if (PostTransaction && IsTargetDescendant &&
                     ((Address->SpecificFlag & EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE) != EFI_ACPI_MEMORY_RESOURCE_SPECIFIC_FLAG_CACHEABLE_PREFETCHABLE)) {
            if (BarBase < LINUX_ROOTPORT7_MEM_BASE ||
                BarBase + BarLength - 1 > LINUX_ROOTPORT7_MEM_END) {
              Bar1LogPrint(
                L"POST-AUDIT CHILD NON-PREFETCH BAR OUTSIDE ROOT PORT 7 WINDOW: %04x:%02x:%02x.%x BAR%u [0x%016Lx-0x%016Lx].\n",
                Records[Index].Segment,
                Records[Index].Bus,
                Records[Index].Device,
                Records[Index].Function,
                Bar,
                BarBase,
                BarBase + BarLength - 1
                );
              Conflict = TRUE;
            }
          }

          if (PostTransaction &&
              (RangesOverlap(BarBase, BarLength,
                             WINDOWS_CONFLICT_RANGE1_BASE,
                             WINDOWS_CONFLICT_RANGE1_END - WINDOWS_CONFLICT_RANGE1_BASE + 1) ||
               RangesOverlap(BarBase, BarLength,
                             WINDOWS_CONFLICT_RANGE2_BASE,
                             WINDOWS_CONFLICT_RANGE2_END - WINDOWS_CONFLICT_RANGE2_BASE + 1))) {
            Bar1LogPrint(
              L"WINDOWS-REPORTED RANGE COLLISION: PCI BAR at %04x:%02x:%02x.%x BAR%u [0x%016Lx-0x%016Lx] intersects a historically conflicting Windows resource range.\n",
              Records[Index].Segment,
              Records[Index].Bus,
              Records[Index].Device,
              Records[Index].Function,
              Bar,
              BarBase,
              BarBase + BarLength - 1
              );
            Conflict = TRUE;
          }

          if (RangesOverlap (
                BarBase,
                BarLength,
                AMD_TARGET_BAR0_BASE,
                TargetLength
                )) {
          Bar1LogPrint (
            L"CONFLICT PCI BAR: %04x:%02x:%02x.%x BAR%u [0x%016Lx-0x%016Lx] overlaps target aperture [0x%016Lx-0x%016Lx].\n",
            Records[Index].Segment,
            Records[Index].Bus,
            Records[Index].Device,
            Records[Index].Function,
            Bar,
            BarBase,
            BarBase + BarLength - 1,
            AMD_TARGET_BAR0_BASE,
            AMD_TARGET_APERTURE_END
            );
            Conflict = TRUE;
          }
        }
      } else if (PostTransaction &&
                 Address->ResType == ACPI_ADDRESS_SPACE_TYPE_IO &&
                   Address->AddrLen != 0 &&
                   Address->AddrRangeMin <= MAX_UINT64 - (Address->AddrLen - 1)) {
          IsTargetDescendant = (TargetBusRangeValid &&
                                Records[Index].Segment == Records[TargetBridgeIndex].Segment &&
                                Records[Index].Bus >= TargetSecondaryBus &&
                                Records[Index].Bus <= TargetSubordinateBus);
          if (IsTargetDescendant) {
            if (Address->AddrRangeMin < 0xD000 ||
                Address->AddrRangeMin + Address->AddrLen - 1 > 0xDFFF) {
              Bar1LogPrint(
                L"POST-AUDIT ROOT PORT 7 CHILD I/O BAR OUTSIDE D000-DFFF: %04x:%02x:%02x.%x BAR%u [0x%Lx-0x%Lx].\n",
                Records[Index].Segment,
                Records[Index].Bus,
                Records[Index].Device,
                Records[Index].Function,
                Bar,
                Address->AddrRangeMin,
                Address->AddrRangeMin + Address->AddrLen - 1
                );
              Conflict = TRUE;
            }
          } else if (RangesOverlap(Address->AddrRangeMin, Address->AddrLen, 0xD000, 0x1000)) {
            Bar1LogPrint(
              L"WINDOWS-REPORTED I/O RANGE COLLISION: PCI I/O BAR at %04x:%02x:%02x.%x BAR%u [0x%Lx-0x%Lx] overlaps D000-DFFF.\n",
              Records[Index].Segment,
              Records[Index].Bus,
              Records[Index].Device,
              Records[Index].Function,
              Bar,
              Address->AddrRangeMin,
              Address->AddrRangeMin + Address->AddrLen - 1
              );
            Conflict = TRUE;
          }
        }

      FreePool(Resources);
    }

  }

  //
  // Check all other Type-1 bridges. A sibling bridge forwarding any part of
  // the proposed aperture can claim the same address range. The target bridge
  // itself is excluded; its window is what this transaction will replace.
  //
  for (Index = 0; Index < Count; Index++) {
    if (Records[Index].PciIo == NULL ||
        Records[Index].HeaderType != PCI_HEADER_TYPE_BRIDGE ||
        Index == TargetBridgeIndex) {
      continue;
    }

    if (PostTransaction && TargetBusRangeValid &&
        Records[Index].Segment == Records[TargetBridgeIndex].Segment &&
        Records[Index].Bus >= TargetSecondaryBus &&
        Records[Index].Bus <= TargetSubordinateBus) {
      continue;
    }

    if (EFI_ERROR(Read32(Records[Index].PciIo, 0x20, &Window))) {
      Bar1LogPrint (
        L"RESOURCE AUDIT INCOMPLETE: cannot read memory window at %04x:%02x:%02x.%x.\n",
        Records[Index].Segment,
        Records[Index].Bus,
        Records[Index].Device,
        Records[Index].Function
        );
      AuditIncomplete = TRUE;
      continue;
    }

    WindowBase = ((UINT64)(Window & 0x0000FFF0U)) << 16;
    WindowLimit = (((UINT64)((Window >> 16) & 0x0000FFF0U)) << 16) | 0xFFFFFULL;
    if (PostTransaction && WindowBase <= WindowLimit &&
        (RangesOverlap(WindowBase, WindowLimit - WindowBase + 1,
                       WINDOWS_CONFLICT_RANGE1_BASE,
                       WINDOWS_CONFLICT_RANGE1_END - WINDOWS_CONFLICT_RANGE1_BASE + 1) ||
         RangesOverlap(WindowBase, WindowLimit - WindowBase + 1,
                       WINDOWS_CONFLICT_RANGE2_BASE,
                       WINDOWS_CONFLICT_RANGE2_END - WINDOWS_CONFLICT_RANGE2_BASE + 1))) {
      Bar1LogPrint(
        L"WINDOWS-REPORTED RANGE CLAIMED BY BRIDGE: %04x:%02x:%02x.%x memory window [0x%016Lx-0x%016Lx].\n",
        Records[Index].Segment,
        Records[Index].Bus,
        Records[Index].Device,
        Records[Index].Function,
        WindowBase,
        WindowLimit
        );
      Conflict = TRUE;
    }

    if (WindowBase <= WindowLimit &&
        WindowBase <= AMD_TARGET_APERTURE_END &&
        AMD_TARGET_BAR0_BASE <= WindowLimit) {
      Bar1LogPrint (
        L"CONFLICT PCI BRIDGE MEMORY WINDOW: %04x:%02x:%02x.%x [0x%016Lx-0x%016Lx] overlaps target aperture.\n",
        Records[Index].Segment,
        Records[Index].Bus,
        Records[Index].Device,
        Records[Index].Function,
        WindowBase,
        WindowLimit
        );
      Conflict = TRUE;
    }

    if (EFI_ERROR(Read32(Records[Index].PciIo, 0x24, &Window))) {
      Bar1LogPrint (
        L"RESOURCE AUDIT INCOMPLETE: cannot read prefetch window at %04x:%02x:%02x.%x.\n",
        Records[Index].Segment,
        Records[Index].Bus,
        Records[Index].Device,
        Records[Index].Function
        );
      AuditIncomplete = TRUE;
      continue;
    }

    BaseType = (UINT8)(Window & 0x0F);
    LimitType = (UINT8)((Window >> 16) & 0x0F);
    Is64Bit = (BaseType == 1 && LimitType == 1);
    if ((!Is64Bit && (BaseType != 0 || LimitType != 0))) {
      continue;
    }

    WindowBase = ((UINT64)(Window & 0x0000FFF0U)) << 16;
    WindowLimit = (((UINT64)((Window >> 16) & 0x0000FFF0U)) << 16) | 0xFFFFFULL;

    if (Is64Bit) {
      if (EFI_ERROR(Read32(Records[Index].PciIo, 0x28, &UpperBase)) ||
          EFI_ERROR(Read32(Records[Index].PciIo, 0x2C, &UpperLimit))) {
        Bar1LogPrint (
          L"RESOURCE AUDIT INCOMPLETE: cannot read 64-bit prefetch window at %04x:%02x:%02x.%x; refusing transaction.\n",
          Records[Index].Segment,
          Records[Index].Bus,
          Records[Index].Device,
          Records[Index].Function
          );
        AuditIncomplete = TRUE;
        continue;
      }

      WindowBase |= ((UINT64)UpperBase << 32);
      WindowLimit |= ((UINT64)UpperLimit << 32);
    }

    if (PostTransaction && WindowBase <= WindowLimit &&
        (RangesOverlap(WindowBase, WindowLimit - WindowBase + 1,
                       WINDOWS_CONFLICT_RANGE1_BASE,
                       WINDOWS_CONFLICT_RANGE1_END - WINDOWS_CONFLICT_RANGE1_BASE + 1) ||
         RangesOverlap(WindowBase, WindowLimit - WindowBase + 1,
                       WINDOWS_CONFLICT_RANGE2_BASE,
                       WINDOWS_CONFLICT_RANGE2_END - WINDOWS_CONFLICT_RANGE2_BASE + 1))) {
      Bar1LogPrint(
        L"WINDOWS-REPORTED RANGE CLAIMED BY PREFETCH BRIDGE: %04x:%02x:%02x.%x [0x%016Lx-0x%016Lx].\n",
        Records[Index].Segment,
        Records[Index].Bus,
        Records[Index].Device,
        Records[Index].Function,
        WindowBase,
        WindowLimit
        );
      Conflict = TRUE;
    }

    if (WindowBase <= WindowLimit &&
        WindowBase <= AMD_TARGET_APERTURE_END &&
        AMD_TARGET_BAR0_BASE <= WindowLimit) {
      Bar1LogPrint (
        L"CONFLICT PCI BRIDGE PREFETCH WINDOW: %04x:%02x:%02x.%x [0x%016Lx-0x%016Lx] overlaps target aperture.\n",
        Records[Index].Segment,
        Records[Index].Bus,
        Records[Index].Device,
        Records[Index].Function,
        WindowBase,
        WindowLimit
        );
      Conflict = TRUE;
    }

    if (PostTransaction) {
      if (EFI_ERROR(Read32(Records[Index].PciIo, 0x1C, &IoWindow))) {
        Bar1LogPrint(
          L"POST-AUDIT INCOMPLETE: cannot read sibling bridge I/O window at %04x:%02x:%02x.%x.\n",
          Records[Index].Segment,
          Records[Index].Bus,
          Records[Index].Device,
          Records[Index].Function
          );
        AuditIncomplete = TRUE;
      } else {
        IoBaseType = (UINT8)(IoWindow & 0x0F);
        IoLimitType = (UINT8)((IoWindow >> 16) & 0x0F);
        Io32Bit = (IoBaseType == 1 && IoLimitType == 1);
        if ((IoBaseType == 0 && IoLimitType == 0) || Io32Bit) {
          IoBase = ((UINT64)(IoWindow & 0x000000F0U)) << 8;
          IoEnd = (((UINT64)((IoWindow >> 8) & 0x000000F0U)) << 8) | 0xFFFULL;
          if (Io32Bit) {
            if (EFI_ERROR(Read32(Records[Index].PciIo, 0x30, &IoUpper))) {
              Bar1LogPrint(
                L"POST-AUDIT INCOMPLETE: cannot read sibling bridge upper I/O window at %04x:%02x:%02x.%x.\n",
                Records[Index].Segment,
                Records[Index].Bus,
                Records[Index].Device,
                Records[Index].Function
                );
              AuditIncomplete = TRUE;
            } else {
              IoBase |= ((UINT64)(IoUpper & 0xFFFFU) << 16);
              IoEnd |= ((UINT64)(IoUpper >> 16) << 16);
            }
          }

          if (IoBase <= IoEnd &&
              RangesOverlap(IoBase, IoEnd - IoBase + 1, 0xD000, 0x1000)) {
            Bar1LogPrint(
              L"WINDOWS-REPORTED I/O RANGE CLAIMED BY BRIDGE: %04x:%02x:%02x.%x [0x%Lx-0x%Lx] overlaps D000-DFFF.\n",
              Records[Index].Segment,
              Records[Index].Bus,
              Records[Index].Device,
              Records[Index].Function,
              IoBase,
              IoEnd
              );
            Conflict = TRUE;
          }
        }
      }
    }
  }

  //
  // Walk the complete UEFI physical memory map, not merely the two endpoint
  // BAR ranges. Any allocated RAM, firmware reservation, or existing MMIO
  // descriptor inside the proposed aperture can prevent safe reassignment.
  //
  Map = NULL;
  MapSize = 0;
  DescSize = 0;
  Status = gBS->GetMemoryMap(&MapSize, Map, &MapKey, &DescSize, &DescVersion);
  if (Status != EFI_BUFFER_TOO_SMALL ||
      DescSize < sizeof(EFI_MEMORY_DESCRIPTOR)) {
    Bar1LogPrint (L"RESOURCE AUDIT INCOMPLETE: GetMemoryMap sizing failed (%r).\n", Status);
    return EFI_NOT_READY;
  }

  MapSize += DescSize * 8;
  Status = gBS->AllocatePool(EfiLoaderData, MapSize, (VOID **)&Map);
  if (EFI_ERROR(Status) || Map == NULL) {
    Bar1LogPrint (L"RESOURCE AUDIT INCOMPLETE: cannot allocate memory-map snapshot (%r).\n", Status);
    return EFI_OUT_OF_RESOURCES;
  }

  Status = gBS->GetMemoryMap(&MapSize, Map, &MapKey, &DescSize, &DescVersion);
  if (EFI_ERROR(Status)) {
    gBS->FreePool(Map);
    Bar1LogPrint (L"RESOURCE AUDIT INCOMPLETE: GetMemoryMap failed (%r).\n", Status);
    return EFI_NOT_READY;
  }

  for (Offset = 0; Offset + DescSize <= MapSize; Offset += DescSize) {
    Desc = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)Map + Offset);
    if (!IsBlockingMemoryType(Desc->Type)) {
      continue;
    }

    if (Desc->NumberOfPages == 0 ||
        Desc->NumberOfPages > (MAX_UINT64 / EFI_PAGE_SIZE) ||
        Desc->PhysicalStart >
          MAX_UINT64 - ((UINT64)Desc->NumberOfPages * EFI_PAGE_SIZE - 1)) {
      Bar1LogPrint (L"RESOURCE AUDIT INCOMPLETE: invalid UEFI memory descriptor encountered; refusing transaction.\n");
      AuditIncomplete = TRUE;
      continue;
    }

    DescBase = Desc->PhysicalStart;
    DescLength = (UINT64)Desc->NumberOfPages * EFI_PAGE_SIZE;

    //
    // A UEFI MMIO descriptor that fully contains the already-allocated
    // target root-bridge window is the parent aperture reservation itself,
    // not a competing endpoint allocation. Other overlapping MMIO descriptors
    // remain blockers and are reported.
    //
    if (Desc->Type == EfiMemoryMappedIO &&
        TargetRootWindowCovered &&
        DescBase <= TargetRootWindowBase &&
        DescBase + DescLength - 1 >= TargetRootWindowEnd) {
      continue;
    }

    if (PostTransaction &&
        Desc->Type != EfiMemoryMappedIO &&
        (RangesOverlap(DescBase, DescLength,
                       WINDOWS_CONFLICT_RANGE1_BASE,
                       WINDOWS_CONFLICT_RANGE1_END - WINDOWS_CONFLICT_RANGE1_BASE + 1) ||
         RangesOverlap(DescBase, DescLength,
                       WINDOWS_CONFLICT_RANGE2_BASE,
                       WINDOWS_CONFLICT_RANGE2_END - WINDOWS_CONFLICT_RANGE2_BASE + 1))) {
      Bar1LogPrint(
        L"WINDOWS-REPORTED RANGE UNAVAILABLE IN UEFI MEMORY MAP: type=%u [0x%016Lx-0x%016Lx].\n",
        Desc->Type,
        DescBase,
        DescBase + DescLength - 1
        );
      Conflict = TRUE;
    }

    if (RangesOverlap (
          DescBase,
          DescLength,
          AMD_TARGET_BAR0_BASE,
          TargetLength
          )) {
      Bar1LogPrint (
        L"CONFLICT UEFI MEMORY MAP: type=%u [0x%016Lx-0x%016Lx] overlaps target aperture [0x%016Lx-0x%016Lx].\n",
        Desc->Type,
        DescBase,
        DescBase + DescLength - 1,
        AMD_TARGET_BAR0_BASE,
        AMD_TARGET_APERTURE_END
        );
      Conflict = TRUE;
    }
  }

  gBS->FreePool(Map);

  if (AuditIncomplete) {
    Bar1LogPrint (L"RESOURCE AUDIT INCOMPLETE: at least one resource could not be inspected; no PCI writes performed.\n");
    return EFI_NOT_READY;
  }

  if (Conflict) {
    Bar1LogPrint (L"RESOURCE AUDIT FAILED: one or more existing allocations block the RX 570 aperture; no PCI writes performed.\n");
    return EFI_ACCESS_DENIED;
  }

  Bar1LogPrint (L"RESOURCE AUDIT PASS: no PCI BAR, sibling bridge window, host root-bridge aperture, or blocking UEFI memory descriptor overlaps the complete 64-bit target aperture.\n");
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
RunAmdRx570Preflight(IN EFI_HANDLE ImageHandle)
{
  EFI_STATUS Status;
  EFI_STATUS VbeStatus;
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN I;
  AMD_PCI_RECORD *Records;
  UINTN GpuIndex;
  UINTN BridgeIndex;
  UINTN BestSecondary;
  UINT32 Cap;
  UINT32 Ctrl;
  UINTN RebarOffset;
  UINT32 BarLow;
  UINT32 BarHigh;
  UINT32 Bar2Low;
  UINT32 Bar2High;
  UINT64 Bar2Base;
  UINT64 BarBase;
  UINT64 BarSize;
  UINT32 Supported;
  UINTN CurrentSize;
  BOOLEAN Bar2Prefetchable;
  UINT32 BusNumbers;
  UINT8 Primary;
  UINT8 Secondary;
  UINT8 Subordinate;
  UINT32 Id;
  UINT32 Header;
  UINTN Segment;
  UINTN Bus;
  UINTN Device;
  UINTN Function;
  Handles = NULL;
  Records = NULL;
  Count = 0;
  GpuIndex = MAX_UINTN;
  BridgeIndex = MAX_UINTN;
  BestSecondary = 0;

  Bar1LogPrint(L"\n=== AMD RX 570 MINIMAL PCIe ReBAR PREFLIGHT ===\n");
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiPciIoProtocolGuid,
                                  NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) return Status;
  Records = AllocateZeroPool(sizeof(*Records) * Count);
  if (Records == NULL) {
    FreePool(Handles);
    return EFI_OUT_OF_RESOURCES;
  }

  for (I = 0; I < Count; I++) {
    EFI_PCI_IO_PROTOCOL *PciIo = NULL;
    Status = gBS->OpenProtocol(Handles[I], &gEfiPciIoProtocolGuid,
                               (VOID **)&PciIo, ImageHandle, NULL,
                               EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (EFI_ERROR(Status) || PciIo == NULL) continue;
    if (EFI_ERROR(PciIo->GetLocation(PciIo, &Segment, &Bus, &Device, &Function)) ||
        EFI_ERROR(Read32(PciIo, PCI_CFG_VENDOR_DEVICE, &Id)) ||
        EFI_ERROR(Read32(PciIo, 0x0C, &Header))) {
      gBS->CloseProtocol(Handles[I], &gEfiPciIoProtocolGuid, ImageHandle, NULL);
      continue;
    }
    Records[I].Handle = Handles[I];
    Records[I].PciIo = PciIo;
    Records[I].Segment = Segment;
    Records[I].Bus = Bus;
    Records[I].Device = Device;
    Records[I].Function = Function;
    Records[I].VendorDevice = Id;
    Records[I].HeaderType = (UINT8)((Header >> 16) & PCI_HEADER_TYPE_MASK);
    if ((UINT16)Id == AMD_VENDOR_ID &&
        (UINT16)(Id >> 16) == AMD_POLARIS_DEVICE_ID) {
      GpuIndex = I;
    }
  }

  if (GpuIndex == MAX_UINTN) {
    Status = EFI_NOT_FOUND;
    Bar1LogPrint(L"RX 570 PCI ID 1002:67DF not found in Clover PCI I/O handles.\n");
    goto Exit;
  }


  // Find the nearest Type-1 bridge whose secondary/subordinate bus range
  // contains the GPU's bus. Highest secondary bus is the closest ancestor
  // among the enumerated bridge handles.
  for (I = 0; I < Count; I++) {
    if (Records[I].PciIo == NULL ||
        Records[I].HeaderType != PCI_HEADER_TYPE_BRIDGE ||
        Records[I].Segment != Records[GpuIndex].Segment) continue;
    if (EFI_ERROR(Read32(Records[I].PciIo, PCI_CFG_BUS_NUMBERS, &BusNumbers))) continue;
    Primary = (UINT8)(BusNumbers & 0xFF);
    Secondary = (UINT8)((BusNumbers >> 8) & 0xFF);
    Subordinate = (UINT8)((BusNumbers >> 16) & 0xFF);
    if (Primary <= Records[GpuIndex].Bus &&
        Secondary <= Records[GpuIndex].Bus &&
        Subordinate >= Records[GpuIndex].Bus &&
        Secondary >= BestSecondary) {
      BestSecondary = Secondary;
      BridgeIndex = I;
    }
  }

  Status = FindRebarBar0(Records[GpuIndex].PciIo, &Cap, &Ctrl, &RebarOffset);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"Standard PCIe Resizable BAR entry for BAR0 not found: %r\n", Status);
    goto Exit;
  }

  Supported = (Cap >> 4);
  CurrentSize = (Ctrl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK;

  if ((Supported & (1U << REBAR_4G_SIZE_INDEX)) == 0) {
    Bar1LogPrint(L"BAR0 does not advertise 4-GiB support; refusing to proceed.\n");
    Status = EFI_UNSUPPORTED;
    goto Exit;
  }

  if (EFI_ERROR(Read32(Records[GpuIndex].PciIo, PCI_CFG_BAR0, &BarLow)) ||
      EFI_ERROR(Read32(Records[GpuIndex].PciIo, PCI_CFG_BAR0 + 4, &BarHigh)) ||
      EFI_ERROR(Read32(Records[GpuIndex].PciIo, 0x18, &Bar2Low)) ||
      EFI_ERROR(Read32(Records[GpuIndex].PciIo, 0x1C, &Bar2High))) {
    Status = EFI_DEVICE_ERROR;
    goto Exit;
  }
  if ((BarLow & 1) != 0 || (BarLow & PCI_BAR_MEM_TYPE_MASK) != PCI_BAR_MEM_TYPE_64) {
    Bar1LogPrint(L"BAR0 is not a 64-bit memory BAR; refusing to resize.\n");
    Status = EFI_UNSUPPORTED;
    goto Exit;
  }
  BarBase = ((UINT64)BarHigh << 32) | (BarLow & ~0xFULL);
  BarSize = (CurrentSize < 44) ? (1ULL << (20 + CurrentSize)) : 0;

  if ((Bar2Low & 1) != 0 ||
      (Bar2Low & PCI_BAR_MEM_TYPE_MASK) != PCI_BAR_MEM_TYPE_64) {
    Bar1LogPrint(L"BAR2 is not the expected 64-bit memory BAR; refusing to assume its layout.\n");
    Status = EFI_UNSUPPORTED;
    goto Exit;
  }
  Bar2Base = ((UINT64)Bar2High << 32) | (Bar2Low & ~0xFULL);
  Bar2Prefetchable = ((Bar2Low & PCI_BAR_MEM_PREFETCH) != 0);

  //
  // Narrow, machine-specific transaction. The target BDFs and IDs are
  // deliberately fixed to the verified T7500 topology; no other bridge or
  // PCI function is modified.
  //
  {
    EFI_PCI_IO_PROTOCOL *Gpu;
    EFI_PCI_IO_PROTOCOL *Bridge;
    UINT32 GpuCmdStatus, BridgeCmdStatus;
    UINT32 OldPref, OldPrefBaseHi, OldPrefLimitHi;
    UINT32 OldMemWindow;
    BOOLEAN MemWindowRepaired;
    UINT32 OldBar0Low, OldBar0High, OldBar2Low, OldBar2High;
    UINT32 OldRebarCtrl, NewRebarCtrl, Verify;
    UINT32 BridgeId;
    UINT32 BridgeBuses;
    EFI_STATUS TxStatus;
    EFI_STATUS RollbackStatus;

    Gpu = Records[GpuIndex].PciIo;
    Bridge = (BridgeIndex == MAX_UINTN) ? NULL : Records[BridgeIndex].PciIo;
    TxStatus = EFI_UNSUPPORTED;
    OldMemWindow = 0;
    MemWindowRepaired = FALSE;

    if (Bridge == NULL ||
        Records[GpuIndex].Segment != 0 || Records[GpuIndex].Bus != 4 ||
        Records[GpuIndex].Device != 0 || Records[GpuIndex].Function != 0 ||
        Records[BridgeIndex].Segment != 0 || Records[BridgeIndex].Bus != 0 ||
        Records[BridgeIndex].Device != 7 || Records[BridgeIndex].Function != 0 ||
        (UINT16)Records[BridgeIndex].VendorDevice != 0x8086 ||
        (UINT16)(Records[BridgeIndex].VendorDevice >> 16) != 0x340E ||
        (UINT16)Records[GpuIndex].VendorDevice != AMD_VENDOR_ID ||
        (UINT16)(Records[GpuIndex].VendorDevice >> 16) != AMD_POLARIS_DEVICE_ID) {
      Bar1LogPrint(L"ABORT: PCI topology/IDs do not exactly match T7500 00:07.0 -> RX 570 04:00.0.\n");
      Status = EFI_UNSUPPORTED;
      goto Exit;
    }

    if (!Bar2Prefetchable || (BarLow & PCI_BAR_MEM_PREFETCH) == 0 ||
        (Bar2Low & PCI_BAR_MEM_TYPE_MASK) != PCI_BAR_MEM_TYPE_64) {
      Bar1LogPrint(L"ABORT: BAR0/BAR2 are not the expected 64-bit prefetchable layout.\n");
      Status = EFI_UNSUPPORTED;
      goto Exit;
    }
    if (EFI_ERROR(Read32(Bridge, PCI_CFG_VENDOR_DEVICE, &BridgeId)) ||
        EFI_ERROR(Read32(Gpu, PCI_CFG_STATUS_COMMAND, &GpuCmdStatus)) ||
        EFI_ERROR(Read32(Bridge, PCI_CFG_STATUS_COMMAND, &BridgeCmdStatus)) ||
        EFI_ERROR(Read32(Bridge, PCI_CFG_BUS_NUMBERS, &BridgeBuses)) ||
        EFI_ERROR(Read32(Bridge, PCI_CFG_PREF_WINDOW, &OldPref)) ||
        EFI_ERROR(Read32(Bridge, PCI_CFG_PREF_BASE_UPPER, &OldPrefBaseHi)) ||
        EFI_ERROR(Read32(Bridge, PCI_CFG_PREF_LIMIT_UPPER, &OldPrefLimitHi)) ||
        EFI_ERROR(Read32(Gpu, PCI_CFG_BAR0, &OldBar0Low)) ||
        EFI_ERROR(Read32(Gpu, PCI_CFG_BAR0 + 4, &OldBar0High)) ||
        EFI_ERROR(Read32(Gpu, 0x18, &OldBar2Low)) ||
        EFI_ERROR(Read32(Gpu, 0x1C, &OldBar2High)) ||
        EFI_ERROR(Read32(Gpu, RebarOffset + 4, &OldRebarCtrl))) {
      Bar1LogPrint(L"ABORT: could not snapshot all transaction registers.\n");
      Status = EFI_DEVICE_ERROR;
      goto Exit;
    }
    // PCI_VENDOR_ID is the low halfword; PCI_DEVICE_ID is the high halfword.
    // Read32(0x00) therefore returns 0x340E8086 for Intel 8086:340E.
    if ((UINT16)BridgeId != 0x8086 || (UINT16)(BridgeId >> 16) != 0x340E ||
        (BridgeBuses & 0x00FFFFFFU) != 0x00040400U ||
        (GpuCmdStatus & 0x0002) == 0 || (BridgeCmdStatus & 0x0002) == 0) {
      Bar1LogPrint(L"ABORT: bridge identity/bus or memory-decode mismatch (id=%08x buses=%08x gpuCmd=%04x bridgeCmd=%04x).\n",
            BridgeId, BridgeBuses, (UINT16)GpuCmdStatus, (UINT16)BridgeCmdStatus);
      Status = EFI_UNSUPPORTED;
      goto Exit;
    }
    if (((OldRebarCtrl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK) != CurrentSize ||
        ((OldRebarCtrl & REBAR_BAR_INDEX_MASK) != 0)) {
      Bar1LogPrint(L"ABORT: ReBAR control changed since capability discovery.\n");
      Status = EFI_COMPROMISED_DATA;
      goto Exit;
    }
    if (CurrentSize != 8 || BarBase != 0x00000000E0000000ULL ||
        Bar2Base != 0x00000000F0000000ULL || BarSize != 0x10000000ULL ||
        OldPref != 0xF011E001U || OldPrefBaseHi != 0 || OldPrefLimitHi != 0) {
      Bar1LogPrint(L"ABORT: original BAR allocation or 00:07.0 window does not exactly match the captured baseline.\n");
      Status = EFI_UNSUPPORTED;
      goto Exit;
    }

    Status = AuditTargetApertureConflicts(ImageHandle, Records, Count, GpuIndex, BridgeIndex, FALSE);
    if (EFI_ERROR(Status)) {
      Bar1LogPrint(L"ABORT: global resource-conflict audit did not pass; no PCI writes performed.\n");
      goto Exit;
    }

    // Query VBE while Clover's original GOP and the RX 570's original BAR
    // mapping are still intact. This probe is read-only and translates the
    // reported LFB address to the planned BAR0 location for future GOP work.
    // The existing Clover GOP remains connected throughout this transaction.
    VbeStatus = ProbeAmdVbeModes(0x00000000E0000000ULL,
                                 0x0000000010000000ULL,
                                 AMD_TARGET_BAR0_BASE,
                                 AMD_TARGET_BAR0_SIZE);
    Bar1LogStatus(L"AMD VBE LFB discovery (pre-remap, diagnostic only)", VbeStatus);

    Bar1LogPrint(L"TRANSACTION SNAPSHOT: GPU command=%04x bridge command=%04x ReBAR ctrl=%08x\n",
          (UINT16)GpuCmdStatus, (UINT16)BridgeCmdStatus, OldRebarCtrl);
    Bar1LogPrint(L"TRANSACTION SNAPSHOT: bridge pref=%08x upperBase=%08x upperLimit=%08x\n",
          OldPref, OldPrefBaseHi, OldPrefLimitHi);
    Bar1LogPrint(L"TARGET: BAR0=0x%016Lx/4GiB BAR2=0x%016Lx/2MiB pref-window-low=%08x upper=%u:%u\n",
          AMD_TARGET_BAR0_BASE, AMD_TARGET_BAR2_BASE, AMD_TARGET_PREF_LOW,
          AMD_TARGET_PREF_BASE_HI, AMD_TARGET_PREF_LIMIT_HI);

    // Keep Clover's GOP driver connected; do not Stop(), reconnect, or
    // validate it during this PCI experiment. Its framebuffer may become
    // stale when BAR0 moves, so suppress console writes after this point.
    Bar1LogEvent(L"Clover GOP left connected; console output suppressed before BAR relocation");
    Bar1LogDisableConsole();

    // Quiesce endpoint and forwarding decode while resource windows
    // and BARs are being changed. Preserve every command bit except Memory
    // Space Enable; I/O decode and bus mastering are left unchanged.
    TxStatus = Write16(Gpu, PCI_CFG_COMMAND,
                       (UINT16)(GpuCmdStatus & 0xFFFFU) & (UINT16)~0x0002U);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Read32(Gpu, PCI_CFG_STATUS_COMMAND, &Verify);
    if (EFI_ERROR(TxStatus) || (Verify & 0x0002U) != 0) {
      TxStatus = EFI_DEVICE_ERROR;
      goto Rollback;
    }

    TxStatus = Write16(Bridge, PCI_CFG_COMMAND,
                       (UINT16)(BridgeCmdStatus & 0xFFFFU) & (UINT16)~0x0002U);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Read32(Bridge, PCI_CFG_COMMAND, &Verify);
    if (EFI_ERROR(TxStatus) || (Verify & 0x0002U) != 0) {
      TxStatus = EFI_DEVICE_ERROR;
      goto Rollback;
    }

    //
    // Repair only the exact Windows-observed Root Port 7 memory-window
    // mismatch (DFD00000-DFFFFFFF), and only if Linux's F7C00000-F7DFFFFF
    // replacement is covered by the host bridge and preserves every
    // downstream non-prefetchable BAR. Other ranges are never guessed.
    //
    TxStatus = TryRepairRootPort7MemoryWindow(
                 ImageHandle,
                 Records,
                 Count,
                 GpuIndex,
                 BridgeIndex,
                 &OldMemWindow,
                 &MemWindowRepaired
                 );
    if (EFI_ERROR(TxStatus)) goto Rollback;

    // Select 4 GiB for BAR0 while endpoint memory decoding is disabled.
    NewRebarCtrl = (OldRebarCtrl & ~(REBAR_SIZE_MASK << REBAR_SIZE_SHIFT)) |
                   (REBAR_4G_SIZE_INDEX << REBAR_SIZE_SHIFT);
    TxStatus = Write32(Gpu, RebarOffset + 4, NewRebarCtrl);
    if (EFI_ERROR(TxStatus)) goto Rollback;

    // Assign the two verified 64-bit prefetchable BARs.
    TxStatus = Write32(Gpu, PCI_CFG_BAR0 + 4, (UINT32)(AMD_TARGET_BAR0_BASE >> 32));
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Write32(Gpu, PCI_CFG_BAR0, (OldBar0Low & 0xFU) |
                       (UINT32)(AMD_TARGET_BAR0_BASE & 0xFFFFFFF0ULL));
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Write32(Gpu, 0x1C, (UINT32)(AMD_TARGET_BAR2_BASE >> 32));
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Write32(Gpu, 0x18, (OldBar2Low & 0xFU) |
                       (UINT32)(AMD_TARGET_BAR2_BASE & 0xFFFFFFF0ULL));
    if (EFI_ERROR(TxStatus)) goto Rollback;

    // Program only 00:07.0's 64-bit prefetchable window. The base/limit
    // upper dwords must be installed before enabling the new low fields.
    TxStatus = Write32(Bridge, PCI_CFG_PREF_WINDOW, 0x0000FFF1U);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Write32(Bridge, PCI_CFG_PREF_BASE_UPPER, AMD_TARGET_PREF_BASE_HI);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Write32(Bridge, PCI_CFG_PREF_LIMIT_UPPER, AMD_TARGET_PREF_LIMIT_HI);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Write32(Bridge, PCI_CFG_PREF_WINDOW, AMD_TARGET_PREF_LOW);
    if (EFI_ERROR(TxStatus)) goto Rollback;

    // Verify each field separately and log the observed value. This identifies
    // the exact register that a firmware/bridge silently rejects or masks.
    Bar1LogPrint(L"VERIFY PHASE: checking ReBAR and GPU BAR assignments.\n");
    TxStatus = VerifyConfig32(L"GPU ReBAR control", Gpu, RebarOffset + 4,
                              (REBAR_SIZE_MASK << REBAR_SIZE_SHIFT),
                              (REBAR_4G_SIZE_INDEX << REBAR_SIZE_SHIFT));
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = VerifyConfig32(L"GPU BAR0 low", Gpu, PCI_CFG_BAR0,
                              0xFFFFFFF0U,
                              (UINT32)(AMD_TARGET_BAR0_BASE & 0xFFFFFFF0ULL));
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = VerifyConfig32(L"GPU BAR0 high", Gpu, PCI_CFG_BAR0 + 4,
                              0xFFFFFFFFU,
                              (UINT32)(AMD_TARGET_BAR0_BASE >> 32));
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = VerifyConfig32(L"GPU BAR2 low", Gpu, 0x18, 0xFFFFFFF0U,
                              (UINT32)(AMD_TARGET_BAR2_BASE & 0xFFFFFFF0ULL));
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = VerifyConfig32(L"GPU BAR2 high", Gpu, 0x1C, 0xFFFFFFFFU,
                              (UINT32)(AMD_TARGET_BAR2_BASE >> 32));
    if (EFI_ERROR(TxStatus)) goto Rollback;

    Bar1LogPrint(L"VERIFY PHASE: checking 00:07.0 prefetch window.\n");
    // The low dword contains two 16-bit registers. Bit 0 of BOTH
    // halves advertises a 64-bit prefetch window; bits 3:1 and 19:17
    // are reserved and are not part of the address comparison.
    TxStatus = VerifyConfig32(L"bridge prefetch low", Bridge, PCI_CFG_PREF_WINDOW,
                              0xFFF1FFF1U, AMD_TARGET_PREF_LOW);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = VerifyConfig32(L"bridge prefetch upper base", Bridge,
                              PCI_CFG_PREF_BASE_UPPER, 0xFFFFFFFFU,
                              AMD_TARGET_PREF_BASE_HI);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = VerifyConfig32(L"bridge prefetch upper limit", Bridge,
                              PCI_CFG_PREF_LIMIT_UPPER, 0xFFFFFFFFU,
                              AMD_TARGET_PREF_LIMIT_HI);
    if (EFI_ERROR(TxStatus)) goto Rollback;

    // Restore bridge forwarding first, then re-enable the endpoint.
    TxStatus = Write16(Bridge, PCI_CFG_COMMAND, (UINT16)BridgeCmdStatus);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    if (EFI_ERROR(Read32(Bridge, PCI_CFG_COMMAND, &Verify)) ||
        (Verify & 0xFFFFU) != (BridgeCmdStatus & 0xFFFFU)) {
      TxStatus = EFI_DEVICE_ERROR; goto Rollback;
    }

    TxStatus = Write16(Gpu, PCI_CFG_COMMAND, (UINT16)GpuCmdStatus);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    if (EFI_ERROR(Read32(Gpu, PCI_CFG_STATUS_COMMAND, &Verify)) ||
        (Verify & 0xFFFFU) != (GpuCmdStatus & 0xFFFFU)) {
      TxStatus = EFI_DEVICE_ERROR; goto Rollback;
    }

    Bar1LogPrint(L"=== POST-TRANSACTION GLOBAL RESOURCE AUDIT ===\n");
    TxStatus = AuditTargetApertureConflicts(
                 ImageHandle,
                 Records,
                 Count,
                 GpuIndex,
                 BridgeIndex,
                 TRUE
                 );
    if (EFI_ERROR(TxStatus)) {
      Bar1LogPrint(L"POST-TRANSACTION AUDIT FAILED: rolling back the PCI transaction.\n");
      goto Rollback;
    }

    Bar1LogPrint(L"PCI TRANSACTION PASS: RX 570 BAR0=4GiB at 0x%016Lx, BAR2 at 0x%016Lx; PCI register readback passed. GOP usability is a separate, unverified result.\n",
          AMD_TARGET_BAR0_BASE, AMD_TARGET_BAR2_BASE);
    Bar1LogPrint(L"WARNING: Clover/Windows ACPI resource descriptions have not been rewritten; validate Windows enumeration before normal use.\n");
    Status = EFI_SUCCESS;
    goto Exit;

Rollback:
    Bar1LogPrint(L"TRANSACTION FAILURE: %r; attempting register rollback.\n", TxStatus);
    RollbackStatus = EFI_SUCCESS;
    // Keep both endpoint and forwarding decode disabled during restoration.
    if (EFI_ERROR(Write16(Gpu, PCI_CFG_COMMAND,
          (UINT16)(GpuCmdStatus & 0xFFFFU) & (UINT16)~0x0002U))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write16(Bridge, PCI_CFG_COMMAND,
          (UINT16)(BridgeCmdStatus & 0xFFFFU) & (UINT16)~0x0002U))) RollbackStatus = EFI_DEVICE_ERROR;
    // Restore old size before restoring the old, smaller BAR0 address.
    if (EFI_ERROR(Write32(Gpu, RebarOffset + 4, OldRebarCtrl))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Gpu, PCI_CFG_BAR0 + 4, OldBar0High))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Gpu, PCI_CFG_BAR0, OldBar0Low))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Gpu, 0x1C, OldBar2High))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Gpu, 0x18, OldBar2Low))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Bridge, PCI_CFG_PREF_WINDOW, 0x0000FFF1U))) RollbackStatus = EFI_DEVICE_ERROR;
    if (MemWindowRepaired &&
        EFI_ERROR(Write32(Bridge, 0x20, OldMemWindow))) {
      RollbackStatus = EFI_DEVICE_ERROR;
    }
    if (EFI_ERROR(Write32(Bridge, PCI_CFG_PREF_BASE_UPPER, OldPrefBaseHi))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Bridge, PCI_CFG_PREF_LIMIT_UPPER, OldPrefLimitHi))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Bridge, PCI_CFG_PREF_WINDOW, OldPref))) RollbackStatus = EFI_DEVICE_ERROR;
    if (RollbackStatus == EFI_SUCCESS) {
      if (EFI_ERROR(Write16(Bridge, PCI_CFG_COMMAND, (UINT16)BridgeCmdStatus))) RollbackStatus = EFI_DEVICE_ERROR;
      if (RollbackStatus == EFI_SUCCESS &&
          EFI_ERROR(Write16(Gpu, PCI_CFG_COMMAND, (UINT16)GpuCmdStatus))) {
        RollbackStatus = EFI_DEVICE_ERROR;
      }
    }

    Bar1LogPrint(L"ROLLBACK %s\n", EFI_ERROR(RollbackStatus) ? L"FAILED - do not continue boot" : L"completed");
    Status = EFI_ERROR(RollbackStatus) ? EFI_ABORTED : TxStatus;
  }

Exit:
  for (I = 0; I < Count; I++) {
    if (Records[I].PciIo != NULL) {
      gBS->CloseProtocol(Records[I].Handle, &gEfiPciIoProtocolGuid,
                         ImageHandle, NULL);
    }
  }
  if (Records != NULL) FreePool(Records);
  if (Handles != NULL) FreePool(Handles);
  return Status;
}

EFI_STATUS
EFIAPI
RunAmdRx570Transaction(IN EFI_HANDLE ImageHandle)
{
  return RunAmdRx570Preflight(ImageHandle);
}
