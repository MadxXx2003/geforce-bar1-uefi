// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  Clover-oriented AMD Polaris Resizable BAR preflight.

  The T7500 has legacy BIOS firmware. This application is expected to be
  launched by Clover, which supplies the UEFI environment. Do not assume
  native DXE GCD services are present.

  This first AMD implementation is deliberately fail-closed: it discovers
  the RX 570, its standard PCIe Resizable BAR capability and the closest
  upstream PCI bridge, but does not change PCI configuration space unless a
  future implementation can reserve and publish a safe resource aperture.
**/
#include <Uefi.h>
#include <Protocol/PciIo.h>
#include <Protocol/PciRootBridgeIo.h>
#include <Protocol/PciHostBridgeResourceAllocation.h>
#include <Protocol/AcpiTable.h>
#include <Protocol/GraphicsOutput.h>
#include <Guid/Acpi.h>
#include <IndustryStandard/Acpi20.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>
#include "Bar1Log.h"
#include <Library/UefiLib.h>
#include <Library/MemoryAllocationLib.h>

#define AMD_VENDOR_ID              0x1002
#define AMD_POLARIS_DEVICE_ID      0x67DF
#define PCI_CFG_VENDOR_DEVICE      0x00
#define PCI_CFG_COMMAND            0x04
#define PCI_CFG_CLASS_REVISION     0x08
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
  UINT32 ClassRevision;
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
#define PCI_CFG_BAR_FIRST       0x10
#define PCI_CFG_BAR_LAST        0x24
#define PCI_CFG_CAP_PTR         0x34
#define PCI_CFG_MEM_WINDOW      0x20
#define PCI_CFG_IO_WINDOW       0x1C
#define DIAG_RESOURCE_MAX       256

STATIC
VOID
DumpResourceBytes(IN CONST CHAR16 *Label, IN VOID *Resources)
{
  UINT8 *P;
  UINTN Offset;
  UINTN Length;
  UINTN I;
  UINT8 Tag;

  Bar1LogPrint(L"%s: ", Label);
  if (Resources == NULL) {
    Bar1LogPrint(L"<NULL>\n");
    return;
  }
  P = (UINT8 *)Resources;
  Offset = 0;
  while (Offset < DIAG_RESOURCE_MAX) {
    if (Offset + 3 > DIAG_RESOURCE_MAX) break;
    Tag = P[Offset];
    if ((Tag & 0x80) != 0) {
      Length = (UINTN)P[Offset + 1] | ((UINTN)P[Offset + 2] << 8);
      if (Offset + 3 + Length > DIAG_RESOURCE_MAX) {
        Bar1LogPrint(L"\n  descriptor exceeds diagnostic bound\n");
        return;
      }
      Bar1LogPrint(L"\n  [%03x] L:%02x len=%u :", Offset, Tag, Length);
      for (I = 0; I < Length + 3; I++) Bar1LogPrint(L" %02x", P[Offset + I]);
      Offset += Length + 3;
    } else {
      Length = Tag & 0x07;
      Bar1LogPrint(L"\n  [%03x] S:%02x len=%u :", Offset, Tag, Length);
      for (I = 0; I < Length + 1; I++) Bar1LogPrint(L" %02x", P[Offset + I]);
      Offset += Length + 1;
      if ((Tag & 0x78) == 0x78) {
        Bar1LogPrint(L"\n");
        return;
      }
    }
  }
  Bar1LogPrint(L"\n  no EndTag within %u bytes; output truncated\n", DIAG_RESOURCE_MAX);
}

STATIC
VOID
DumpGpuPcieLink(IN EFI_PCI_IO_PROTOCOL *PciIo)
{
  UINT32 Value;
  UINTN Pointer;
  UINTN Guard;
  UINT8 Id;
  UINT8 Next;
  UINT32 LinkCapability;
  UINT32 LinkControlStatus;
  UINT32 CommandStatus;

  if (EFI_ERROR(Read32(PciIo, PCI_CFG_STATUS_COMMAND, &CommandStatus)) ||
      (((CommandStatus >> 16) & 0x10) == 0)) {
    Bar1LogPrint(L"  PCIe conventional capability list not advertised\n");
    return;
  }
  if (EFI_ERROR(Read32(PciIo, PCI_CFG_CAP_PTR, &Value))) return;
  Pointer = Value & 0xFF;
  Guard = 0;
  while (Pointer >= 0x40 && Pointer < 0x100 && Guard++ < 48) {
    if (EFI_ERROR(Read32(PciIo, Pointer, &Value))) break;
    Id = (UINT8)Value;
    Next = (UINT8)(Value >> 8);
    if (Id == 0x10) {
      if (!EFI_ERROR(Read32(PciIo, Pointer + 0x0C, &LinkCapability)) &&
          !EFI_ERROR(Read32(PciIo, Pointer + 0x10, &LinkControlStatus))) {
        Bar1LogPrint(L"  PCIe Link: maxSpeed=%u maxWidth=x%u currentSpeed=%u currentWidth=x%u rawCap=%08x rawCtlSta=%08x\n",
              LinkCapability & 0xF, (LinkCapability >> 4) & 0x3F,
              (LinkControlStatus >> 16) & 0xF,
              (LinkControlStatus >> 20) & 0x3F,
              LinkCapability, LinkControlStatus);
      }
      return;
    }
    if (Next == 0 || Next <= Pointer || (Next & 3) != 0) break;
    Pointer = Next;
  }
  Bar1LogPrint(L"  PCI Express conventional capability not found\n");
}

STATIC
VOID
DumpRootBridgeProtocols(IN EFI_HANDLE ImageHandle)
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN I;
  EFI_PCI_ROOT_BRIDGE_IO_PROTOCOL *RootIo;
  UINT64 Supports;
  UINT64 Attributes;
  VOID *Resources;

  Handles = NULL;
  Count = 0;
  Bar1LogPrint(L"\n--- PCI ROOT BRIDGE I/O PROTOCOLS ---\n");
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiPciRootBridgeIoProtocolGuid,
                                  NULL, &Count, &Handles);
  Bar1LogPrint(L"LocateHandleBuffer(RootBridgeIo): %r count=%u\n", Status, Count);
  if (EFI_ERROR(Status)) return;
  for (I = 0; I < Count; I++) {
    RootIo = NULL;
    Status = gBS->OpenProtocol(Handles[I], &gEfiPciRootBridgeIoProtocolGuid,
                               (VOID **)&RootIo, ImageHandle, NULL,
                               EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    Bar1LogPrint(L"RootBridge handle[%u]=%p open=%r", I, Handles[I], Status);
    if (EFI_ERROR(Status) || RootIo == NULL) {
      Bar1LogPrint(L"\n");
      continue;
    }
    Bar1LogPrint(L" segment=%u parent=%p\n", RootIo->SegmentNumber, RootIo->ParentHandle);
    Supports = 0;
    Attributes = 0;
    Status = RootIo->GetAttributes(RootIo, &Supports, &Attributes);
    Bar1LogPrint(L"  GetAttributes=%r supported=0x%016Lx active=0x%016Lx\n",
          Status, Supports, Attributes);
    Resources = NULL;
    Status = RootIo->Configuration(RootIo, &Resources);
    Bar1LogPrint(L"  Configuration(current root resources)=%r\n", Status);
    if (!EFI_ERROR(Status)) DumpResourceBytes(L"  current descriptors", Resources);
    gBS->CloseProtocol(Handles[I], &gEfiPciRootBridgeIoProtocolGuid,
                       ImageHandle, NULL);
  }
  FreePool(Handles);
}

STATIC
VOID
DumpHostBridgeAllocation(IN EFI_HANDLE ImageHandle)
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN I;
  EFI_PCI_HOST_BRIDGE_RESOURCE_ALLOCATION_PROTOCOL *Host;
  EFI_HANDLE RootHandle;
  UINTN RootCount;
  UINT64 Attributes;
  VOID *Proposed;

  Handles = NULL;
  Count = 0;
  RootCount = 0;
  Bar1LogPrint(L"\n--- PCI HOST BRIDGE RESOURCE ALLOCATION ---\n");
  Status = gBS->LocateHandleBuffer(ByProtocol,
                    &gEfiPciHostBridgeResourceAllocationProtocolGuid,
                    NULL, &Count, &Handles);
  Bar1LogPrint(L"LocateHandleBuffer(HostBridgeResourceAllocation)=%r count=%u\n",
        Status, Count);
  if (EFI_ERROR(Status)) return;
  for (I = 0; I < Count; I++) {
    Host = NULL;
    Status = gBS->OpenProtocol(Handles[I],
                    &gEfiPciHostBridgeResourceAllocationProtocolGuid,
                    (VOID **)&Host, ImageHandle, NULL,
                    EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    Bar1LogPrint(L"HostBridge handle[%u]=%p open=%r\n", I, Handles[I], Status);
    if (EFI_ERROR(Status) || Host == NULL) continue;
    RootHandle = NULL;
    while (RootCount < 32) {
      Status = Host->GetNextRootBridge(Host, &RootHandle);
      if (EFI_ERROR(Status)) {
        Bar1LogPrint(L"  GetNextRootBridge=%r after %u roots\n", Status, RootCount);
        break;
      }
      RootCount++;
      Bar1LogPrint(L"  Root[%u]=%p\n", RootCount, RootHandle);
      Attributes = 0;
      Status = Host->GetAllocAttributes(Host, RootHandle, &Attributes);
      Bar1LogPrint(L"    GetAllocAttributes=%r flags=0x%016Lx MEM64=%s combinePMEM=%s\n",
            Status, Attributes,
            ((Attributes & EFI_PCI_HOST_BRIDGE_MEM64_DECODE) != 0) ? L"YES" : L"NO",
            ((Attributes & EFI_PCI_HOST_BRIDGE_COMBINE_MEM_PMEM) != 0) ? L"YES" : L"NO");
      Proposed = NULL;
      Status = Host->GetProposedResources(Host, RootHandle, &Proposed);
      Bar1LogPrint(L"    GetProposedResources(read-only)=%r\n", Status);
      if (!EFI_ERROR(Status)) DumpResourceBytes(L"    proposed descriptors", Proposed);
    }
    gBS->CloseProtocol(Handles[I],
                    &gEfiPciHostBridgeResourceAllocationProtocolGuid,
                    ImageHandle, NULL);
  }
  FreePool(Handles);
}

STATIC
VOID
DumpGopState(IN EFI_HANDLE ImageHandle)
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN I;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  EFI_PCI_IO_PROTOCOL *PciIo;
  UINTN Seg, Bus, Dev, Func;
  UINT32 Mode;

  Handles = NULL;
  Count = 0;
  Bar1LogPrint(L"\n--- GOP / FRAMEBUFFER SNAPSHOT (NO MODE CHANGES) ---\n");
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiGraphicsOutputProtocolGuid,
                                  NULL, &Count, &Handles);
  Bar1LogPrint(L"LocateHandleBuffer(GOP)=%r count=%u\n", Status, Count);
  if (EFI_ERROR(Status)) return;
  for (I = 0; I < Count; I++) {
    Gop = NULL;
    Status = gBS->OpenProtocol(Handles[I], &gEfiGraphicsOutputProtocolGuid,
                               (VOID **)&Gop, ImageHandle, NULL,
                               EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    Bar1LogPrint(L"GOP[%u] handle=%p open=%r\n", I, Handles[I], Status);
    if (EFI_ERROR(Status) || Gop == NULL || Gop->Mode == NULL) continue;
    Bar1LogPrint(L"  MaxMode=%u CurrentMode=%u FrameBufferBase=0x%016Lx FrameBufferSize=0x%Lx\n",
          Gop->Mode->MaxMode, Gop->Mode->Mode,
          Gop->Mode->FrameBufferBase, (UINT64)Gop->Mode->FrameBufferSize);
    if (Gop->Mode->FrameBufferSize != 0 &&
        Gop->Mode->FrameBufferBase <= MAX_UINT64 - (Gop->Mode->FrameBufferSize - 1)) {
      UINT64 FbEnd;
      FbEnd = Gop->Mode->FrameBufferBase + Gop->Mode->FrameBufferSize - 1;
      Bar1LogPrint(L"  FramebufferEnd=0x%016Lx overlapsTargetBAR0=%s overlapsTargetBAR2=%s\n",
            FbEnd,
            (Gop->Mode->FrameBufferBase <= 0x3FFFFFFFFULL && FbEnd >= 0x300000000ULL) ? L"YES" : L"NO",
            (Gop->Mode->FrameBufferBase <= 0x4001FFFFFULL && FbEnd >= 0x400000000ULL) ? L"YES" : L"NO");
    }
    if (Gop->Mode->Info != NULL) {
      Bar1LogPrint(L"  Active=%ux%u stride=%u pixelFormat=%u version=%u infoSize=%u\n",
            Gop->Mode->Info->HorizontalResolution,
            Gop->Mode->Info->VerticalResolution,
            Gop->Mode->Info->PixelsPerScanLine,
            Gop->Mode->Info->PixelFormat,
            Gop->Mode->Info->Version, Gop->Mode->SizeOfInfo);
    }
    PciIo = NULL;
    Status = gBS->OpenProtocol(Handles[I], &gEfiPciIoProtocolGuid,
                               (VOID **)&PciIo, ImageHandle, NULL,
                               EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (!EFI_ERROR(Status) && PciIo != NULL) {
      if (!EFI_ERROR(PciIo->GetLocation(PciIo, &Seg, &Bus, &Dev, &Func)))
        Bar1LogPrint(L"  Same-handle PCI location=%04x:%02x:%02x.%x\n", Seg, Bus, Dev, Func);
      gBS->CloseProtocol(Handles[I], &gEfiPciIoProtocolGuid, ImageHandle, NULL);
    } else {
      Bar1LogPrint(L"  Same-handle PCI I/O unavailable (%r); GOP may be child handle\n", Status);
    }
    for (Mode = 0; Mode < Gop->Mode->MaxMode && Mode < 64; Mode++) {
      EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
      UINTN InfoSize;
      Info = NULL;
      InfoSize = 0;
      Status = Gop->QueryMode(Gop, Mode, &InfoSize, &Info);
      if (!EFI_ERROR(Status) && Info != NULL) {
        Bar1LogPrint(L"  Mode[%u]=%ux%u stride=%u format=%u\n", Mode,
              Info->HorizontalResolution, Info->VerticalResolution,
              Info->PixelsPerScanLine, Info->PixelFormat);
        FreePool(Info);
      } else {
        Bar1LogPrint(L"  Mode[%u] QueryMode=%r\n", Mode, Status);
      }
    }
    gBS->CloseProtocol(Handles[I], &gEfiGraphicsOutputProtocolGuid,
                       ImageHandle, NULL);
  }
  FreePool(Handles);
}

STATIC
VOID
ScanAmlForCrs(IN CONST CHAR16 *Label, IN UINT8 *Table, IN UINTN Length)
{
  UINTN I;
  UINTN J;
  UINTN Found;
  Found = 0;
  if (Table == NULL || Length < sizeof(EFI_ACPI_DESCRIPTION_HEADER)) return;
  for (I = sizeof(EFI_ACPI_DESCRIPTION_HEADER); I + 4 < Length; I++) {
    // AML NameOp followed by the literal "_CRS". This is a locator only:
    // it does not evaluate a Method(_CRS) or decode a Buffer resource template.
    if ((Table[I] == 0x08 || Table[I] == 0x14) && Table[I + 1] == '_' &&
        Table[I + 2] == 'C' && Table[I + 3] == 'R' && Table[I + 4] == 'S') {
      Bar1LogPrint(L"  %s AML _CRS NameOp candidate at table+0x%Lx:", Label, (UINT64)I);
      for (J = 0; J < 32 && I + J < Length; J++) Bar1LogPrint(L" %02x", Table[I + J]);
      Bar1LogPrint(L"\n");
      if (++Found >= 16) break;
    }
  }
  if (Found == 0) Bar1LogPrint(L"  %s: no literal AML NameOp _CRS found (may be encoded/inherited/method-scoped)\n", Label);
}

STATIC
VOID
DumpAcpiTables(IN EFI_SYSTEM_TABLE *SystemTable)
{
  UINTN I;
  EFI_ACPI_2_0_ROOT_SYSTEM_DESCRIPTION_POINTER *Rsdp;
  EFI_ACPI_DESCRIPTION_HEADER *Xsdt;
  EFI_ACPI_DESCRIPTION_HEADER *Table;
  UINTN EntryCount;
  UINTN T;
  UINT64 Address;
  UINT32 Signature;
  UINT32 Length;
  UINT8 *Bytes;
  EFI_STATUS Status;
  EFI_ACPI_2_0_FIXED_ACPI_DESCRIPTION_TABLE *Fadt;
  UINT64 DsdtAddress;

  Bar1LogPrint(L"\n--- ACPI CONFIGURATION TABLE / AML _CRS LOCATORS ---\n");
  {
    EFI_HANDLE *AcpiHandles;
    UINTN AcpiCount;
    AcpiHandles = NULL;
    AcpiCount = 0;
    Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiAcpiTableProtocolGuid,
                                     NULL, &AcpiCount, &AcpiHandles);
    Bar1LogPrint(L"EFI_ACPI_TABLE_PROTOCOL handles: %r count=%u\n", Status, AcpiCount);
    if (!EFI_ERROR(Status) && AcpiHandles != NULL) FreePool(AcpiHandles);
  }
  Rsdp = NULL;
  for (I = 0; I < SystemTable->NumberOfTableEntries; I++) {
    if (CompareGuid(&SystemTable->ConfigurationTable[I].VendorGuid,
                    &gEfiAcpi20TableGuid)) {
      Rsdp = (EFI_ACPI_2_0_ROOT_SYSTEM_DESCRIPTION_POINTER *)
             SystemTable->ConfigurationTable[I].VendorTable;
      break;
    }
  }
  Bar1LogPrint(L"ConfigurationTable entries=%u ACPI2 RSDP=%p\n",
        SystemTable->NumberOfTableEntries, Rsdp);
  if (Rsdp == NULL) {
    Bar1LogPrint(L"No ACPI 2.0 RSDP configuration-table entry found.\n");
    return;
  }
  Bar1LogPrint(L"RSDP revision=%u length=%u RSDT=0x%08x XSDT=0x%016Lx\n",
        Rsdp->Revision, Rsdp->Length, Rsdp->RsdtAddress, Rsdp->XsdtAddress);
  if (Rsdp->XsdtAddress == 0) {
    Bar1LogPrint(L"No XSDT pointer; only RSDT is available. No 64-bit table walk attempted.\n");
    return;
  }
  Xsdt = (EFI_ACPI_DESCRIPTION_HEADER *)(UINTN)Rsdp->XsdtAddress;
  if (Xsdt->Signature != SIGNATURE_32('X','S','D','T') ||
      Xsdt->Length < sizeof(EFI_ACPI_DESCRIPTION_HEADER)) {
    Bar1LogPrint(L"XSDT signature/length invalid: sig=0x%08x len=%u\n",
          Xsdt->Signature, Xsdt->Length);
    return;
  }
  EntryCount = (Xsdt->Length - sizeof(EFI_ACPI_DESCRIPTION_HEADER)) / sizeof(UINT64);
  if (EntryCount > 128) EntryCount = 128;
  Bar1LogPrint(L"XSDT=%p length=%u tableEntries=%u\n", Xsdt, Xsdt->Length, EntryCount);
  for (T = 0; T < EntryCount; T++) {
    Address = ((UINT64 *)(Xsdt + 1))[T];
    if (Address == 0) continue;
    Table = (EFI_ACPI_DESCRIPTION_HEADER *)(UINTN)Address;
    Signature = Table->Signature;
    Length = Table->Length;
    Bar1LogPrint(L"  ACPI[%u] addr=0x%016Lx sig=%c%c%c%c len=%u rev=%u\n",
          T, Address, (CHAR16)(Signature & 0xFF),
          (CHAR16)((Signature >> 8) & 0xFF),
          (CHAR16)((Signature >> 16) & 0xFF),
          (CHAR16)((Signature >> 24) & 0xFF), Length, Table->Revision);
    if (Length < sizeof(EFI_ACPI_DESCRIPTION_HEADER) || Length > 0x100000) continue;
    Bytes = (UINT8 *)Table;
    if (Signature == SIGNATURE_32('F','A','C','P') &&
        Length >= OFFSET_OF(EFI_ACPI_2_0_FIXED_ACPI_DESCRIPTION_TABLE, XDsdt) + sizeof(UINT64)) {
      Fadt = (EFI_ACPI_2_0_FIXED_ACPI_DESCRIPTION_TABLE *)Table;
      DsdtAddress = (Fadt->XDsdt != 0) ? Fadt->XDsdt : Fadt->Dsdt;
      Bar1LogPrint(L"  FADT DSDT pointer=0x%016Lx\n", DsdtAddress);
      if (DsdtAddress != 0) {
        EFI_ACPI_DESCRIPTION_HEADER *Dsdt;
        Dsdt = (EFI_ACPI_DESCRIPTION_HEADER *)(UINTN)DsdtAddress;
        if (Dsdt->Signature == SIGNATURE_32('D','S','D','T') &&
            Dsdt->Length >= sizeof(EFI_ACPI_DESCRIPTION_HEADER) &&
            Dsdt->Length <= 0x100000) {
          ScanAmlForCrs(L"DSDT", (UINT8 *)Dsdt, Dsdt->Length);
        }
      }
    }
    if (Signature == SIGNATURE_32('S','S','D','T')) {
      ScanAmlForCrs(L"SSDT", Bytes, Length);
    }
  }
  Bar1LogPrint(L"NOTE: AML _CRS candidates are byte locators only; this build does not execute AML methods.\n");
  Bar1LogPrint(L"RootBridgeIo.Configuration and HostBridge proposed descriptors above are the firmware resource views.\n");
}

STATIC
VOID
DumpPciInventoryAndBridgePath(
  IN AMD_PCI_RECORD *Records,
  IN UINTN Count,
  IN UINTN GpuIndex
  )
{
  UINTN I;
  UINTN Bar;
  UINT32 Value;
  UINT32 CommandStatus;
  UINT32 BusNumbers;
  UINT32 MemWindow;
  UINT32 PrefWindow;
  UINT32 PrefUpperBase;
  UINT32 PrefUpperLimit;
  UINT8 Primary, Secondary, Subordinate;

  Bar1LogPrint(L"\n--- PCI INVENTORY / UPSTREAM BRIDGE WINDOWS ---\n");
  for (I = 0; I < Count; I++) {
    if (Records[I].PciIo == NULL) continue;
    if (EFI_ERROR(Read32(Records[I].PciIo, PCI_CFG_STATUS_COMMAND, &CommandStatus))) continue;
    Bar1LogPrint(L"PCI %04x:%02x:%02x.%x id=%04x:%04x classrev=%08x hdr=%02x cmd=%04x status=%04x\n",
          Records[I].Segment, Records[I].Bus, Records[I].Device, Records[I].Function,
          (UINT16)Records[I].VendorDevice, (UINT16)(Records[I].VendorDevice >> 16),
          Records[I].ClassRevision, Records[I].HeaderType,
          (UINT16)CommandStatus, (UINT16)(CommandStatus >> 16));
    if (I == GpuIndex) {
      DumpGpuPcieLink(Records[I].PciIo);
      for (Bar = 0; Bar < 6; Bar++) {
        if (EFI_ERROR(Read32(Records[I].PciIo, PCI_CFG_BAR_FIRST + Bar * 4, &Value))) break;
        Bar1LogPrint(L"  BAR%u low/raw=0x%08x", Bar, Value);
        if ((Value & 1) == 0 && (Value & PCI_BAR_MEM_TYPE_MASK) == PCI_BAR_MEM_TYPE_64 && Bar < 5) {
          UINT32 High;
          if (!EFI_ERROR(Read32(Records[I].PciIo, PCI_CFG_BAR_FIRST + (Bar + 1) * 4, &High))) {
            Bar1LogPrint(L" high=0x%08x (64-bit pair)", High);
            Bar++;
          }
        }
        Bar1LogPrint(L"\n");
      }
    }
    if (Records[I].HeaderType == PCI_HEADER_TYPE_BRIDGE &&
        !EFI_ERROR(Read32(Records[I].PciIo, PCI_CFG_BUS_NUMBERS, &BusNumbers))) {
      Primary = (UINT8)BusNumbers;
      Secondary = (UINT8)(BusNumbers >> 8);
      Subordinate = (UINT8)(BusNumbers >> 16);
      Read32(Records[I].PciIo, PCI_CFG_MEM_WINDOW, &MemWindow);
      Read32(Records[I].PciIo, PCI_CFG_PREF_WINDOW, &PrefWindow);
      Read32(Records[I].PciIo, PCI_CFG_PREF_BASE_UPPER, &PrefUpperBase);
      Read32(Records[I].PciIo, PCI_CFG_PREF_LIMIT_UPPER, &PrefUpperLimit);
      Bar1LogPrint(L"  BRIDGE buses primary=%u secondary=%u subordinate=%u mem=%08x pref=%08x prefUpperBase=%08x prefUpperLimit=%08x\n",
            Primary, Secondary, Subordinate, MemWindow, PrefWindow,
            PrefUpperBase, PrefUpperLimit);
      if (Records[GpuIndex].Bus >= Secondary &&
          Records[GpuIndex].Bus <= Subordinate &&
          Records[GpuIndex].Segment == Records[I].Segment) {
        Bar1LogPrint(L"  *** GPU BUS IS INSIDE THIS BRIDGE RANGE ***\n");
      }
    }
  }
}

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
    Bar1LogPrint(L"  PCIe ExtCap offset=0x%03x id=0x%04x version=%u next=0x%03x\\n",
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

      Bar1LogPrint(L"  ReBAR capability has %u BAR entries\\n", Count);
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
        Bar1LogPrint(L"    ReBAR entry[%u] BAR=%u supported=0x%06x currentSelector=%u\\n",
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

STATIC
BOOLEAN
BridgeCoversRange(
  EFI_PCI_IO_PROTOCOL *Bridge,
  UINT64 Base,
  UINT64 Length
  )
{
  UINT32 Pref;
  UINT32 BaseUpper;
  UINT32 LimitUpper;
  UINT64 WindowBase;
  UINT64 WindowLimit;
  UINT64 End;
  UINT64 BaseField;
  UINT64 LimitField;

  if (Length == 0 || Base > MAX_UINT64 - (Length - 1)) return FALSE;
  End = Base + Length - 1;

  if (EFI_ERROR(Read32(Bridge, PCI_CFG_PREF_WINDOW, &Pref)) ||
      EFI_ERROR(Read32(Bridge, PCI_CFG_PREF_BASE_UPPER, &BaseUpper)) ||
      EFI_ERROR(Read32(Bridge, PCI_CFG_PREF_LIMIT_UPPER, &LimitUpper))) {
    return FALSE;
  }

  // Type-1 prefetchable base/limit use 1-MiB granularity. The upper
  // dwords extend the window when the type bits select 64-bit addressing.
  if (((Pref >> 16) & 0x1) != (Pref & 0x1)) return FALSE;
  if ((Pref & 0x00010001) == 0x00000000) {
    // 32-bit prefetchable window.
    WindowBase = (UINT64)(Pref & 0xFFF0) << 16;
    WindowLimit = ((UINT64)((Pref >> 16) & 0xFFF0) << 16) | 0xFFFFF;
  } else {
    WindowBase = ((UINT64)BaseUpper << 32) |
                 ((UINT64)(Pref & 0xFFF0) << 16);
    WindowLimit = ((UINT64)LimitUpper << 32) |
                  ((UINT64)((Pref >> 16) & 0xFFF0) << 16) | 0xFFFFF;
  }

  BaseField = WindowBase;
  LimitField = WindowLimit;
  return (Base >= BaseField && End <= LimitField);
}

STATIC
EFI_STATUS
RunAmdRx570Preflight(IN EFI_HANDLE ImageHandle)
{
  EFI_STATUS Status;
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

  Bar1LogPrint(L"\n=== AMD RX 570 / CLOVER PCIe ReBAR PREFLIGHT ===\n");
  Bar1LogPrint(L"Platform: legacy-BIOS Dell Precision T7500 booted through Clover.\n");
  Bar1LogPrint(L"No NVIDIA VSEC, USB-C or UCSI operations are used on this path.\n");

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
        EFI_ERROR(Read32(PciIo, PCI_CFG_CLASS_REVISION, &Records[I].ClassRevision)) ||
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

  DumpPciInventoryAndBridgePath(Records, Count, GpuIndex);
  DumpRootBridgeProtocols(ImageHandle);
  DumpHostBridgeAllocation(ImageHandle);
  DumpGopState(ImageHandle);
  DumpAcpiTables(gST);

  Bar1LogPrint(L"GPU found: %04x:%02x:%02x.%x ID=%04x:%04x\n",
        Records[GpuIndex].Segment, Records[GpuIndex].Bus,
        Records[GpuIndex].Device, Records[GpuIndex].Function,
        (UINT16)Records[GpuIndex].VendorDevice,
        (UINT16)(Records[GpuIndex].VendorDevice >> 16));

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

  if (BridgeIndex == MAX_UINTN) {
    Bar1LogPrint(L"Could not identify an upstream Type-1 bridge for the GPU.\n");
  } else {
    Bar1LogPrint(L"Closest enumerated bridge: %04x:%02x:%02x.%x\n",
          Records[BridgeIndex].Segment, Records[BridgeIndex].Bus,
          Records[BridgeIndex].Device, Records[BridgeIndex].Function);
  }

  Status = FindRebarBar0(Records[GpuIndex].PciIo, &Cap, &Ctrl, &RebarOffset);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"Standard PCIe Resizable BAR entry for BAR0 not found: %r\n", Status);
    goto Exit;
  }

  Supported = (Cap >> 4);
  CurrentSize = (Ctrl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK;
  Bar1LogPrint(L"ReBAR BAR0 capability offset: 0x%03x\n", RebarOffset);
  Bar1LogPrint(L"BAR0 supported-size bitmap: 0x%06x\n", Supported);
  Bar1LogPrint(L"BAR0 current size selector: %u (%Lu MiB)\n",
        CurrentSize, 1ULL << (CurrentSize));
  Bar1LogPrint(L"BAR0 4-GiB selector 12 supported: %s\n",
        ((Supported & (1U << REBAR_4G_SIZE_INDEX)) != 0) ? L"YES" : L"NO");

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
  Bar1LogPrint(L"BAR0 current base: 0x%016Lx size: 0x%016Lx\n", BarBase, BarSize);
  Bar1LogPrint(L"BAR0 prefetchable: %s\n",
        ((BarLow & PCI_BAR_MEM_PREFETCH) != 0) ? L"YES" : L"NO");

  if ((Bar2Low & 1) != 0 ||
      (Bar2Low & PCI_BAR_MEM_TYPE_MASK) != PCI_BAR_MEM_TYPE_64) {
    Bar1LogPrint(L"BAR2 is not the expected 64-bit memory BAR; refusing to assume its layout.\n");
    Status = EFI_UNSUPPORTED;
    goto Exit;
  }
  Bar2Base = ((UINT64)Bar2High << 32) | (Bar2Low & ~0xFULL);
  Bar2Prefetchable = ((Bar2Low & PCI_BAR_MEM_PREFETCH) != 0);
  Bar1LogPrint(L"BAR2 current base: 0x%016Lx size: 0x00200000 (known RX 570 layout)\n",
        Bar2Base);
  Bar1LogPrint(L"BAR2 prefetchable: %s\n", Bar2Prefetchable ? L"YES" : L"NO");

  if (BridgeIndex != MAX_UINTN && CurrentSize == REBAR_4G_SIZE_INDEX &&
      BarSize == 0x100000000ULL &&
      (BarBase & (BarSize - 1)) == 0 &&
      BridgeCoversRange(Records[BridgeIndex].PciIo, BarBase, BarSize) &&
      (!Bar2Prefetchable ||
       BridgeCoversRange(Records[BridgeIndex].PciIo, Bar2Base, 0x200000ULL))) {
    Bar1LogPrint(L"Current BAR0 and BAR2 ranges are covered by the closest bridge window.\n");
    Bar1LogPrint(L"Preflight PASS: existing PCI allocation is consistent.\n");
    Status = EFI_SUCCESS;
  } else {
    Bar1LogPrint(L"Preflight incomplete: BAR0/BAR2 allocation is not covered by the bridge window.\n");
    Bar1LogPrint(L"No PCI configuration writes were made.\n");
    Bar1LogPrint(L"Resize is intentionally withheld until Clover host-bridge resource allocation and Windows ACPI handoff are validated.\n");
    Status = EFI_UNSUPPORTED;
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
