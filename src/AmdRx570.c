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
#include <Library/UefiBootServicesTableLib.h>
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

STATIC
EFI_STATUS
Read16(EFI_PCI_IO_PROTOCOL *PciIo, UINTN Offset, UINT16 *Value)
{
  if (PciIo == NULL || Value == NULL) return EFI_INVALID_PARAMETER;
  return PciIo->Pci.Read(PciIo, EfiPciIoWidthUint16, Offset, 1, Value);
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
    if ((Header & 0xFFFF) == PCI_EXT_CAP_ID_REBAR) {
      if (EFI_ERROR(Read32(PciIo, Offset + 4, &Cap)) ||
          EFI_ERROR(Read32(PciIo, Offset + 8, &Ctrl))) {
        return EFI_DEVICE_ERROR;
      }

      // Number of entries is in Control(0)[7:5]; BAR index is in
      // each control register [2:0]. Capability register [31:4]
      // is the supported-size bitmap (bit 12 means 4 GiB).
      Count = (Ctrl >> 5) & 0x7;
      if (Count == 0 || Count > 6) return EFI_COMPROMISED_DATA;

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
  UINT16 Command;

  Handles = NULL;
  Records = NULL;
  Count = 0;
  GpuIndex = MAX_UINTN;
  BridgeIndex = MAX_UINTN;
  BestSecondary = 0;

  Print(L"\n=== AMD RX 570 / CLOVER PCIe ReBAR PREFLIGHT ===\n");
  Print(L"Platform: legacy-BIOS Dell Precision T7500 booted through Clover.\n");
  Print(L"No NVIDIA VSEC, USB-C or UCSI operations are used on this path.\n");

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
    Print(L"RX 570 PCI ID 1002:67DF not found in Clover PCI I/O handles.\n");
    goto Exit;
  }

  Print(L"GPU found: %04x:%02x:%02x.%x ID=%04x:%04x\n",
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
    Print(L"Could not identify an upstream Type-1 bridge for the GPU.\n");
  } else {
    Print(L"Closest enumerated bridge: %04x:%02x:%02x.%x\n",
          Records[BridgeIndex].Segment, Records[BridgeIndex].Bus,
          Records[BridgeIndex].Device, Records[BridgeIndex].Function);
  }

  Status = FindRebarBar0(Records[GpuIndex].PciIo, &Cap, &Ctrl, &RebarOffset);
  if (EFI_ERROR(Status)) {
    Print(L"Standard PCIe Resizable BAR entry for BAR0 not found: %r\n", Status);
    goto Exit;
  }

  Supported = (Cap >> 4);
  CurrentSize = (Ctrl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK;
  Print(L"ReBAR BAR0 capability offset: 0x%03x\n", RebarOffset);
  Print(L"BAR0 supported-size bitmap: 0x%06x\n", Supported);
  Print(L"BAR0 current size selector: %u (%Lu MiB)\n",
        CurrentSize, 1ULL << (CurrentSize));
  Print(L"BAR0 4-GiB selector 12 supported: %s\n",
        ((Supported & (1U << REBAR_4G_SIZE_INDEX)) != 0) ? L"YES" : L"NO");

  if ((Supported & (1U << REBAR_4G_SIZE_INDEX)) == 0) {
    Print(L"BAR0 does not advertise 4-GiB support; refusing to proceed.\n");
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
    Print(L"BAR0 is not a 64-bit memory BAR; refusing to resize.\n");
    Status = EFI_UNSUPPORTED;
    goto Exit;
  }
  BarBase = ((UINT64)BarHigh << 32) | (BarLow & ~0xFULL);
  BarSize = (CurrentSize < 44) ? (1ULL << (20 + CurrentSize)) : 0;
  Print(L"BAR0 current base: 0x%016Lx size: 0x%016Lx\n", BarBase, BarSize);
  Print(L"BAR0 prefetchable: %s\n",
        ((BarLow & PCI_BAR_MEM_PREFETCH) != 0) ? L"YES" : L"NO");

  if ((Bar2Low & 1) != 0 ||
      (Bar2Low & PCI_BAR_MEM_TYPE_MASK) != PCI_BAR_MEM_TYPE_64) {
    Print(L"BAR2 is not the expected 64-bit memory BAR; refusing to assume its layout.\n");
    Status = EFI_UNSUPPORTED;
    goto Exit;
  }
  Bar2Base = ((UINT64)Bar2High << 32) | (Bar2Low & ~0xFULL);
  Bar2Prefetchable = ((Bar2Low & PCI_BAR_MEM_PREFETCH) != 0);
  Print(L"BAR2 current base: 0x%016Lx size: 0x00200000 (known RX 570 layout)\n",
        Bar2Base);
  Print(L"BAR2 prefetchable: %s\n", Bar2Prefetchable ? L"YES" : L"NO");

  if (BridgeIndex != MAX_UINTN && CurrentSize == REBAR_4G_SIZE_INDEX &&
      BarSize == 0x100000000ULL &&
      (BarBase & (BarSize - 1)) == 0 &&
      BridgeCoversRange(Records[BridgeIndex].PciIo, BarBase, BarSize) &&
      (!Bar2Prefetchable ||
       BridgeCoversRange(Records[BridgeIndex].PciIo, Bar2Base, 0x200000ULL))) {
    Print(L"Current BAR0 and BAR2 ranges are covered by the closest bridge window.\n");
    Print(L"Preflight PASS: existing PCI allocation is consistent.\n");
    Status = EFI_SUCCESS;
  } else {
    Print(L"Preflight incomplete: BAR0/BAR2 allocation is not covered by the bridge window.\n");
    Print(L"No PCI configuration writes were made.\n");
    Print(L"Resize is intentionally withheld until Clover host-bridge resource allocation and Windows ACPI handoff are validated.\n");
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
