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
#include <Protocol/GraphicsOutput.h>
#include <Protocol/DriverBinding.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>
#include "Bar1Log.h"
#include "AmdVbe.h"
#include <Library/UefiLib.h>
#include <Library/MemoryAllocationLib.h>

#define AMD_RX570_GOP_MARKER_GUID \
  { 0xA5D7B2E1, 0x9C43, 0x4A61, { 0x8F, 0x20, 0x57, 0x00, 0xA1, 0x1C, 0xE0, 0x01 } }

typedef VOID (EFIAPI *AMD_RX570_GOP_LOG)(IN CONST CHAR16 *Message);

typedef struct {
  UINT32 Signature;
  EFI_DRIVER_BINDING_PROTOCOL *Binding;
  AMD_RX570_GOP_LOG Log;
} AMD_RX570_GOP_DRIVER_MARKER;

STATIC VOID EFIAPI
AmdRx570GopLogCallback(IN CONST CHAR16 *Message)
{
  if (Message != NULL) Bar1LogEvent(Message);
}

#define AMD_RX570_GOP_MARKER_SIGNATURE SIGNATURE_32('R','X','M','K')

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

STATIC
EFI_STATUS
CheckTargetMemoryMap(VOID)
{
  EFI_STATUS Status;
  EFI_MEMORY_DESCRIPTOR *Map;
  EFI_MEMORY_DESCRIPTOR *Desc;
  UINTN MapSize;
  UINTN MapKey;
  UINTN DescSize;
  UINT32 DescVersion;
  UINTN Offset;
  UINT64 DescStart;
  UINT64 DescLength;
  UINT64 DescEnd;
  UINT64 Bar0End;
  UINT64 Bar2End;

  Map = NULL;
  MapSize = 0;
  DescSize = 0;
  Status = gBS->GetMemoryMap(&MapSize, Map, &MapKey, &DescSize, &DescVersion);
  if (Status != EFI_BUFFER_TOO_SMALL || DescSize < sizeof(EFI_MEMORY_DESCRIPTOR)) {
    Bar1LogPrint(L"GetMemoryMap sizing failed: %r descSize=%u\n", Status, DescSize);
    return EFI_UNSUPPORTED;
  }
  MapSize += DescSize * 4;
  Status = gBS->AllocatePool(EfiLoaderData, MapSize, (VOID **)&Map);
  if (EFI_ERROR(Status) || Map == NULL) return EFI_OUT_OF_RESOURCES;

  Status = gBS->GetMemoryMap(&MapSize, Map, &MapKey, &DescSize, &DescVersion);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"GetMemoryMap failed: %r\n", Status);
    gBS->FreePool(Map);
    return Status;
  }

  Bar0End = AMD_TARGET_BAR0_BASE + AMD_TARGET_BAR0_SIZE - 1;
  Bar2End = AMD_TARGET_BAR2_BASE + AMD_TARGET_BAR2_SIZE - 1;

  for (Offset = 0; Offset + DescSize <= MapSize; Offset += DescSize) {
    Desc = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)Map + Offset);
    if (Desc->NumberOfPages == 0 ||
        Desc->NumberOfPages > (MAX_UINT64 / EFI_PAGE_SIZE) ||
        Desc->PhysicalStart > MAX_UINT64 - ((UINT64)Desc->NumberOfPages * EFI_PAGE_SIZE - 1)) {
      continue;
    }
    DescStart = Desc->PhysicalStart;
    DescLength = (UINT64)Desc->NumberOfPages * EFI_PAGE_SIZE;
    DescEnd = DescStart + DescLength - 1;
    if ((DescStart <= Bar0End && DescEnd >= AMD_TARGET_BAR0_BASE) ||
        (DescStart <= Bar2End && DescEnd >= AMD_TARGET_BAR2_BASE)) {
      Bar1LogPrint(L"ABORT: UEFI memory descriptor type=%u overlaps target MMIO: 0x%016Lx-0x%016Lx\n",
            Desc->Type, DescStart, DescEnd);
      gBS->FreePool(Map);
      return EFI_ACCESS_DENIED;
    }
  }

  gBS->FreePool(Map);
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
    UINT32 OldBar0Low, OldBar0High, OldBar2Low, OldBar2High;
    UINT32 OldRebarCtrl, NewRebarCtrl, Verify;
    UINT32 BridgeId;
    UINT32 BridgeBuses;
    EFI_STATUS TxStatus;
    EFI_STATUS RollbackStatus;

    Gpu = Records[GpuIndex].PciIo;
    Bridge = (BridgeIndex == MAX_UINTN) ? NULL : Records[BridgeIndex].PciIo;
    TxStatus = EFI_UNSUPPORTED;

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

    Status = CheckTargetMemoryMap();
    if (EFI_ERROR(Status)) {
      Bar1LogPrint(L"ABORT: target MMIO intersects a UEFI memory-map descriptor.\n");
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

    // Suppress console writes before moving BAR0. After the PCI transaction,
    // DisconnectController() is applied only to the RX 570 PCI function so
    // any Clover graphics driver managing that function is stopped before
    // our dedicated GOP driver is connected. No other device is disconnected.
    Bar1LogEvent(L"Console output suppressed before RX 570 BAR relocation");
    Bar1LogDisableConsole();

    // Disable only the RX 570's memory decoding. Preserve I/O decode and
    // every other command bit. The upstream bridge remains enabled.
    TxStatus = Write16(Gpu, PCI_CFG_COMMAND,
                       (UINT16)(GpuCmdStatus & 0xFFFFU) & (UINT16)~0x0002U);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    TxStatus = Read32(Gpu, PCI_CFG_STATUS_COMMAND, &Verify);
    if (EFI_ERROR(TxStatus) || (Verify & 0x0002U) != 0) {
      TxStatus = EFI_DEVICE_ERROR;
      goto Rollback;
    }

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

    // Restore the original GPU command register exactly, including status
    // bits via the standard config-write semantics used by this platform.
    TxStatus = Write16(Gpu, PCI_CFG_COMMAND, (UINT16)GpuCmdStatus);
    if (EFI_ERROR(TxStatus)) goto Rollback;
    if (EFI_ERROR(Read32(Gpu, PCI_CFG_STATUS_COMMAND, &Verify)) ||
        (Verify & 0xFFFFU) != (GpuCmdStatus & 0xFFFFU)) {
      TxStatus = EFI_DEVICE_ERROR; goto Rollback;
    }

    Bar1LogPrint(L"PCI TRANSACTION PASS: RX 570 BAR0=4GiB at 0x%016Lx, BAR2 at 0x%016Lx; PCI register readback passed.\n",
          AMD_TARGET_BAR0_BASE, AMD_TARGET_BAR2_BASE);

    /*
     * Take exclusive graphics ownership of this one PCI function. First
     * identify the exact AmdRx570GopDxe image via its private marker. Then
     * disconnect drivers managing only 04:00.0 and reconnect using our
     * DriverImageHandle. No bridge, sibling function, or other PCI handle
     * is passed to DisconnectController().
     */
    Bar1LogEvent(L"Starting targeted RX 570 GOP takeover on 0000:04:00.0");
    {
      EFI_STATUS GopStatus;
      EFI_STATUS DisconnectStatus;
      EFI_HANDLE *MarkerHandles = NULL;
      UINTN MarkerCount = 0;
      EFI_HANDLE CandidateImageHandle = NULL;
      AMD_RX570_GOP_DRIVER_MARKER *Marker = NULL;
      EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop = NULL;
      UINTN MarkerIndex;
      EFI_STATUS CandidateStatus = EFI_NOT_FOUND;
      BOOLEAN ExistingGop = FALSE;
      BOOLEAN GopInstalled = FALSE;

      GopStatus = gBS->OpenProtocol(Records[GpuIndex].Handle,
                                    &gEfiGraphicsOutputProtocolGuid,
                                    (VOID **)&Gop, ImageHandle, NULL,
                                    EFI_OPEN_PROTOCOL_GET_PROTOCOL);
      if (!EFI_ERROR(GopStatus)) {
        ExistingGop = TRUE;
        gBS->CloseProtocol(Records[GpuIndex].Handle,
                           &gEfiGraphicsOutputProtocolGuid, ImageHandle, NULL);
        Bar1LogEvent(L"Existing GOP detected on RX 570 controller; disconnecting its driver");
      } else if (GopStatus == EFI_UNSUPPORTED || GopStatus == EFI_NOT_FOUND) {
        Bar1LogEvent(L"No existing GOP protocol on RX 570 controller; proceeding with targeted bind");
      } else {
        Bar1LogStatus(L"RX 570 existing GOP probe", GopStatus);
      }

      GopStatus = gBS->LocateHandleBuffer(ByProtocol, &(EFI_GUID)AMD_RX570_GOP_MARKER_GUID,
                                         NULL, &MarkerCount, &MarkerHandles);
      if (EFI_ERROR(GopStatus) || MarkerCount == 0) {
        Bar1LogStatus(L"AmdRx570GopDxe marker lookup", EFI_NOT_FOUND);
        if (MarkerHandles != NULL) FreePool(MarkerHandles);
        Status = EFI_NOT_FOUND;
        goto Exit;
      }

      Bar1LogPrint(L"Found %u AmdRx570GopDxe marker instance(s); validating each loaded image.\n",
                   MarkerCount);

      /*
       * Disconnect every driver managing only the RX 570 endpoint, even if
       * GOP was not published directly on this controller handle. Some
       * firmware graphics drivers expose GOP on a child handle. The call is
       * deliberately limited to 04:00.0; 04:00.1 and 00:07.0 are untouched.
       */
      DisconnectStatus = gBS->DisconnectController(Records[GpuIndex].Handle,
                                                     NULL, NULL);
      Bar1LogStatus(L"RX 570 targeted DisconnectController", DisconnectStatus);
      if (EFI_ERROR(DisconnectStatus) && DisconnectStatus != EFI_NOT_FOUND) {
        Status = DisconnectStatus;
        goto Exit;
      }

      Gop = NULL;
      GopStatus = gBS->OpenProtocol(Records[GpuIndex].Handle,
                                    &gEfiGraphicsOutputProtocolGuid,
                                    (VOID **)&Gop, ImageHandle, NULL,
                                    EFI_OPEN_PROTOCOL_GET_PROTOCOL);
      if (!EFI_ERROR(GopStatus)) {
        gBS->CloseProtocol(Records[GpuIndex].Handle,
                           &gEfiGraphicsOutputProtocolGuid, ImageHandle, NULL);
        Bar1LogEvent(L"GOP remains on RX 570 controller after targeted disconnect; refusing unsafe protocol theft");
        Status = EFI_ACCESS_DENIED;
        goto Exit;
      }

      /*
       * Clover can leave more than one loaded instance of this driver (for
       * example, when the same EFI image is present in multiple scan paths).
       * Do not assume a singleton marker. Validate each image's marker and
       * try its exact Driver Binding handle until one installs GOP.
       */
      for (MarkerIndex = 0; MarkerIndex < MarkerCount; MarkerIndex++) {
        Marker = NULL;
        CandidateImageHandle = NULL;
        GopStatus = gBS->OpenProtocol(MarkerHandles[MarkerIndex],
                                      &(EFI_GUID)AMD_RX570_GOP_MARKER_GUID,
                                      (VOID **)&Marker, ImageHandle, NULL,
                                      EFI_OPEN_PROTOCOL_GET_PROTOCOL);
        if (!EFI_ERROR(GopStatus) && Marker != NULL &&
            Marker->Signature == AMD_RX570_GOP_MARKER_SIGNATURE &&
            Marker->Binding != NULL &&
            Marker->Binding->ImageHandle == MarkerHandles[MarkerIndex] &&
            Marker->Binding->DriverBindingHandle == MarkerHandles[MarkerIndex]) {
          CandidateImageHandle = Marker->Binding->ImageHandle;
          Marker->Log = AmdRx570GopLogCallback;
          Bar1LogPrint(L"RX 570 GOP candidate[%u] image=%p; callback installed.\n",
                       MarkerIndex, CandidateImageHandle);
        } else {
          Bar1LogPrint(L"RX 570 GOP candidate[%u] failed marker/binding validation.\n",
                       MarkerIndex);
        }
        if (Marker != NULL) {
          if (CandidateImageHandle != NULL && Marker->Binding != NULL) {
            Bar1LogPrint(L"RX 570 GOP candidate[%u] binding=%p supported=%p start=%p stop=%p\n",
                         MarkerIndex, Marker->Binding,
                         Marker->Binding->Supported, Marker->Binding->Start,
                         Marker->Binding->Stop);
          }
          gBS->CloseProtocol(MarkerHandles[MarkerIndex],
                             &(EFI_GUID)AMD_RX570_GOP_MARKER_GUID,
                             ImageHandle, NULL);
          Bar1LogPrint(L"RX 570 GOP candidate[%u] marker CloseProtocol returned.\n",
                       MarkerIndex);
        }
        if (CandidateImageHandle == NULL) continue;

        Bar1LogPrint(L"RX 570 GOP candidate[%u] about to ConnectController controller=%p image=%p.\n",
                     MarkerIndex, Records[GpuIndex].Handle, CandidateImageHandle);
        CandidateStatus = gBS->ConnectController(Records[GpuIndex].Handle,
                                                  &CandidateImageHandle, NULL, FALSE);
        Bar1LogPrint(L"RX 570 GOP candidate[%u] ConnectController status=%r\n",
                     MarkerIndex, CandidateStatus);

        Gop = NULL;
        GopStatus = gBS->OpenProtocol(Records[GpuIndex].Handle,
                                      &gEfiGraphicsOutputProtocolGuid,
                                      (VOID **)&Gop, ImageHandle, NULL,
                                      EFI_OPEN_PROTOCOL_GET_PROTOCOL);
        if (!EFI_ERROR(GopStatus) && Gop != NULL &&
            Gop->Mode != NULL && Gop->Mode->Info != NULL) {
          Bar1LogPrint(L"RX 570 GOP takeover PASS: candidate=%u mode=%u %ux%u framebuffer=0x%016Lx size=0x%Lx\n",
                       MarkerIndex, Gop->Mode->Mode,
                       Gop->Mode->Info->HorizontalResolution,
                       Gop->Mode->Info->VerticalResolution,
                       Gop->Mode->FrameBufferBase,
                       (UINT64)Gop->Mode->FrameBufferSize);
          gBS->CloseProtocol(Records[GpuIndex].Handle,
                             &gEfiGraphicsOutputProtocolGuid, ImageHandle, NULL);
          GopInstalled = TRUE;
          break;
        }
        Bar1LogStatus(L"RX 570 GOP candidate verification", GopStatus);
      }
      FreePool(MarkerHandles);
      if (!GopInstalled) {
        Bar1LogStatus(L"RX 570 GOP takeover failed; last candidate status",
                      CandidateStatus);
        Status = EFI_ERROR(CandidateStatus) ? CandidateStatus : EFI_NOT_FOUND;
        goto Exit;
      }
    }
    Bar1LogPrint(L"WARNING: Clover/Windows ACPI resource descriptions have not been rewritten; validate Windows enumeration before normal use.\n");
    Status = EFI_SUCCESS;
    goto Exit;

Rollback:
    Bar1LogPrint(L"TRANSACTION FAILURE: %r; attempting register rollback.\n", TxStatus);
    RollbackStatus = EFI_SUCCESS;
    // Keep GPU memory decoding disabled during restoration.
    if (EFI_ERROR(Write16(Gpu, PCI_CFG_COMMAND,
          (UINT16)(GpuCmdStatus & 0xFFFFU) & (UINT16)~0x0002U))) RollbackStatus = EFI_DEVICE_ERROR;
    // Restore old size before restoring the old, smaller BAR0 address.
    if (EFI_ERROR(Write32(Gpu, RebarOffset + 4, OldRebarCtrl))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Gpu, PCI_CFG_BAR0 + 4, OldBar0High))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Gpu, PCI_CFG_BAR0, OldBar0Low))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Gpu, 0x1C, OldBar2High))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Gpu, 0x18, OldBar2Low))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Bridge, PCI_CFG_PREF_WINDOW, 0x0000FFF1U))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Bridge, PCI_CFG_PREF_BASE_UPPER, OldPrefBaseHi))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Bridge, PCI_CFG_PREF_LIMIT_UPPER, OldPrefLimitHi))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write32(Bridge, PCI_CFG_PREF_WINDOW, OldPref))) RollbackStatus = EFI_DEVICE_ERROR;
    if (EFI_ERROR(Write16(Gpu, PCI_CFG_COMMAND, (UINT16)GpuCmdStatus))) RollbackStatus = EFI_DEVICE_ERROR;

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
