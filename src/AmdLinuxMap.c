// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  T7500 Linux-map emulation for the RX 570 and Root Port 3.

  This is intentionally limited to 00:03.0, 03:00.0 and 03:00.1.
  It reproduces the observed Linux resource map; it is not a global PCI
  enumerator and does not modify ACPI tables or unrelated bridges.
**/
#include <Uefi.h>
#include <Protocol/PciIo.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiLib.h>
#include "Bar1Log.h"
#include "AmdGop.h"

#define CFG_ID                 0x00
#define CFG_COMMAND            0x04
#define CFG_BAR0               0x10
#define CFG_BUS_NUMBERS        0x18
#define CFG_IO_WINDOW          0x1C
#define CFG_MEM_WINDOW         0x20
#define CFG_PREF_WINDOW        0x24
#define CFG_PREF_BASE_UPPER    0x28
#define CFG_PREF_LIMIT_UPPER   0x2C
#define CFG_IO_UPPER           0x30
#define REBAR_EXT_CAP_ID       0x0015
#define REBAR_SIZE_SHIFT       8
#define REBAR_SIZE_MASK        0x1F
#define REBAR_BAR_MASK         0x07
#define REBAR_SIZE_4G          12
#define PCI_COMMAND_IO         0x0001
#define PCI_COMMAND_MEMORY     0x0002
#define PCI_COMMAND_DECODE     (PCI_COMMAND_IO | PCI_COMMAND_MEMORY)

#define GPU_BAR0_BASE          0x0000000300000000ULL
#define GPU_BAR0_SIZE          0x0000000100000000ULL
#define GPU_BAR2_BASE          0x0000000400000000ULL
#define GPU_BAR2_SIZE          0x0000000000200000ULL
#define GPU_BAR4_IO            0x0000DC01U
#define GPU_BAR5_BASE          0x00000000DC000000ULL
#define GPU_BAR5_SIZE          0x0000000000040000ULL
#define AUDIO_BAR0_BASE        0x00000000DC040000ULL
#define AUDIO_BAR0_SIZE        0x0000000000004000ULL

#define BRIDGE_IO_WINDOW       0x0000D0D0U
#define BRIDGE_IO_UPPER        0x00000000U
#define BRIDGE_MEM_WINDOW      0xDC00DC00U
#define BRIDGE_PREF_WINDOW     0x7FF10001U
#define BRIDGE_PREF_BASE_HI    0x00000003U
#define BRIDGE_PREF_LIMIT_HI   0x00000004U
#define BRIDGE_BUSES           0x00030300U

typedef struct {
  EFI_HANDLE Handle;
  EFI_PCI_IO_PROTOCOL *Io;
  UINTN Bus, Device, Function;
} MAP_PCI;

typedef struct {
  UINT16 GpuCommand, AudioCommand, BridgeCommand;
  UINT32 Bar0Lo, Bar0Hi, Bar2Lo, Bar2Hi, Bar4, Bar5;
  UINT32 AudioBar0, AudioBar0Hi;
  UINT32 RebarControl;
  UINT32 IoWindow, IoUpper, MemWindow;
  UINT32 PrefWindow, PrefBaseHi, PrefLimitHi;
} MAP_SNAPSHOT;

STATIC EFI_STATUS
MapRead32(EFI_PCI_IO_PROTOCOL *Io, UINTN Off, UINT32 *V)
{
  if (Io == NULL || V == NULL) return EFI_INVALID_PARAMETER;
  return Io->Pci.Read(Io, EfiPciIoWidthUint32, Off, 1, V);
}

STATIC EFI_STATUS
MapWrite32(EFI_PCI_IO_PROTOCOL *Io, UINTN Off, UINT32 V)
{
  EFI_STATUS S;
  Bar1LogPciWrite((UINT32)Off, V, 32, TRUE, EFI_SUCCESS);
  S = Io->Pci.Write(Io, EfiPciIoWidthUint32, Off, 1, &V);
  Bar1LogPciWrite((UINT32)Off, V, 32, FALSE, S);
  return S;
}

STATIC EFI_STATUS
MapRead16(EFI_PCI_IO_PROTOCOL *Io, UINTN Off, UINT16 *V)
{
  if (Io == NULL || V == NULL) return EFI_INVALID_PARAMETER;
  return Io->Pci.Read(Io, EfiPciIoWidthUint16, Off, 1, V);
}

STATIC EFI_STATUS
MapWrite16(EFI_PCI_IO_PROTOCOL *Io, UINTN Off, UINT16 V)
{
  EFI_STATUS S;
  Bar1LogPciWrite((UINT32)Off, V, 16, TRUE, EFI_SUCCESS);
  S = Io->Pci.Write(Io, EfiPciIoWidthUint16, Off, 1, &V);
  Bar1LogPciWrite((UINT32)Off, V, 16, FALSE, S);
  return S;
}

STATIC EFI_STATUS
MapFindFunction(EFI_HANDLE Image, UINTN Bus, UINTN Dev, UINTN Fun, MAP_PCI *Out)
{
  EFI_STATUS S;
  EFI_HANDLE *Hs = NULL;
  UINTN N = 0, I, Seg, B, D, F;
  EFI_PCI_IO_PROTOCOL *Io = NULL;
  if (Out == NULL) return EFI_INVALID_PARAMETER;
  ZeroMem(Out, sizeof(*Out));
  S = gBS->LocateHandleBuffer(ByProtocol, &gEfiPciIoProtocolGuid, NULL, &N, &Hs);
  if (EFI_ERROR(S)) return S;
  for (I = 0; I < N; ++I) {
    Io = NULL;
    S = gBS->OpenProtocol(Hs[I], &gEfiPciIoProtocolGuid, (VOID **)&Io,
                         Image, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (EFI_ERROR(S) || Io == NULL) continue;
    S = Io->GetLocation(Io, &Seg, &B, &D, &F);
    if (!EFI_ERROR(S) && Seg == 0 && B == Bus && D == Dev && F == Fun) {
      Out->Handle = Hs[I]; Out->Io = Io;
      Out->Bus = B; Out->Device = D; Out->Function = F;
      FreePool(Hs);
      return EFI_SUCCESS;
    }
    gBS->CloseProtocol(Hs[I], &gEfiPciIoProtocolGuid, Image, NULL);
  }
  FreePool(Hs);
  return EFI_NOT_FOUND;
}

STATIC VOID
MapCloseFunction(EFI_HANDLE Image, MAP_PCI *P)
{
  if (P != NULL && P->Handle != NULL) {
    gBS->CloseProtocol(P->Handle, &gEfiPciIoProtocolGuid, Image, NULL);
    P->Handle = NULL; P->Io = NULL;
  }
}

STATIC EFI_STATUS
MapCheckId(MAP_PCI *P, UINT16 Vendor, UINT16 Device)
{
  UINT32 Id;
  EFI_STATUS S = MapRead32(P->Io, CFG_ID, &Id);
  if (EFI_ERROR(S)) return S;
  return ((UINT16)Id == Vendor && (UINT16)(Id >> 16) == Device)
           ? EFI_SUCCESS : EFI_UNSUPPORTED;
}

STATIC EFI_STATUS
MapFindRebar(MAP_PCI *Gpu, UINTN *ControlOffset, UINT32 *Capability, UINT32 *Control)
{
  UINTN Off = 0x100, Guard = 0, Entries, I;
  UINT32 H, Cap, Ctrl;
  while (Off >= 0x100 && Off <= 0xFFC && Guard++ < 256) {
    if (EFI_ERROR(MapRead32(Gpu->Io, Off, &H)) || H == 0 || H == 0xFFFFFFFF) break;
    if ((H & 0xFFFF) == REBAR_EXT_CAP_ID) {
      if (EFI_ERROR(MapRead32(Gpu->Io, Off + 4, &Cap)) ||
          EFI_ERROR(MapRead32(Gpu->Io, Off + 8, &Ctrl))) return EFI_DEVICE_ERROR;
      Entries = ((Ctrl >> 5) & 7) + 1;
      if (Entries > 6) return EFI_COMPROMISED_DATA;
      for (I = 0; I < Entries; ++I) {
        if (EFI_ERROR(MapRead32(Gpu->Io, Off + 4 + I * 8, &Cap)) ||
            EFI_ERROR(MapRead32(Gpu->Io, Off + 8 + I * 8, &Ctrl))) return EFI_DEVICE_ERROR;
        if ((Ctrl & REBAR_BAR_MASK) == 0) {
          *ControlOffset = Off + 8 + I * 8;
          *Capability = Cap; *Control = Ctrl;
          return EFI_SUCCESS;
        }
      }
      return EFI_NOT_FOUND;
    }
    Off = (H >> 20) & 0xFFF;
    if (Off == 0 || (Off & 3) != 0) break;
  }
  return EFI_NOT_FOUND;
}

STATIC EFI_STATUS
MapSnapshot(MAP_PCI *Gpu, MAP_PCI *Audio, MAP_PCI *Bridge,
            UINTN RebarOff, MAP_SNAPSHOT *S)
{
  EFI_STATUS St;
  if (EFI_ERROR(MapRead16(Gpu->Io, CFG_COMMAND, &S->GpuCommand)) ||
      EFI_ERROR(MapRead16(Audio->Io, CFG_COMMAND, &S->AudioCommand)) ||
      EFI_ERROR(MapRead16(Bridge->Io, CFG_COMMAND, &S->BridgeCommand)) ||
      EFI_ERROR(MapRead32(Gpu->Io, 0x10, &S->Bar0Lo)) ||
      EFI_ERROR(MapRead32(Gpu->Io, 0x14, &S->Bar0Hi)) ||
      EFI_ERROR(MapRead32(Gpu->Io, 0x18, &S->Bar2Lo)) ||
      EFI_ERROR(MapRead32(Gpu->Io, 0x1C, &S->Bar2Hi)) ||
      EFI_ERROR(MapRead32(Gpu->Io, 0x20, &S->Bar4)) ||
      EFI_ERROR(MapRead32(Gpu->Io, 0x24, &S->Bar5)) ||
      EFI_ERROR(MapRead32(Audio->Io, 0x10, &S->AudioBar0)) ||
      EFI_ERROR(MapRead32(Audio->Io, 0x14, &S->AudioBar0Hi)) ||
      EFI_ERROR(MapRead32(Gpu->Io, RebarOff, &S->RebarControl)) ||
      EFI_ERROR(MapRead32(Bridge->Io, CFG_IO_WINDOW, &S->IoWindow)) ||
      EFI_ERROR(MapRead32(Bridge->Io, CFG_IO_UPPER, &S->IoUpper)) ||
      EFI_ERROR(MapRead32(Bridge->Io, CFG_MEM_WINDOW, &S->MemWindow)) ||
      EFI_ERROR(MapRead32(Bridge->Io, CFG_PREF_WINDOW, &S->PrefWindow)) ||
      EFI_ERROR(MapRead32(Bridge->Io, CFG_PREF_BASE_UPPER, &S->PrefBaseHi)) ||
      EFI_ERROR(MapRead32(Bridge->Io, CFG_PREF_LIMIT_UPPER, &S->PrefLimitHi))) {
    St = EFI_DEVICE_ERROR;
    return St;
  }
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
MapVerify(MAP_PCI *Gpu, MAP_PCI *Audio, MAP_PCI *Bridge,
          UINTN RebarOff, UINT32 ExpectedRebar)
{
  EFI_STATUS S;
  UINT32 V, Buses;
  UINT16 BridgeCommand;
#define CHECK32(I,O,M,E,L) do { \
  S = MapRead32((I),(O),&V); \
  Bar1LogPrint(L"MAP VERIFY %-24s got=%08x expected=%08x mask=%08x %s\n", \
    (L),(V),(E),(M),(!EFI_ERROR(S) && ((V)&(M))==((E)&(M)))?L"PASS":L"FAIL"); \
  if (EFI_ERROR(S) || ((V)&(M))!=((E)&(M))) return EFI_DEVICE_ERROR; \
} while (0)
  CHECK32(Gpu->Io, RebarOff, 0x00001F00U, ExpectedRebar, L"ReBAR BAR0 selector");
  CHECK32(Gpu->Io, 0x10, 0xFFFFFFF0U, 0x00000000U, L"GPU BAR0 low");
  CHECK32(Gpu->Io, 0x14, 0xFFFFFFFFU, 0x00000003U, L"GPU BAR0 high");
  CHECK32(Gpu->Io, 0x18, 0xFFFFFFF0U, 0x00000000U, L"GPU BAR2 low");
  CHECK32(Gpu->Io, 0x1C, 0xFFFFFFFFU, 0x00000004U, L"GPU BAR2 high");
  CHECK32(Gpu->Io, 0x20, 0xFFFFFFFCU, GPU_BAR4_IO, L"GPU BAR4 I/O");
  CHECK32(Gpu->Io, 0x24, 0xFFFFFFF0U, (UINT32)GPU_BAR5_BASE, L"GPU BAR5 MMIO");
  CHECK32(Audio->Io, 0x10, 0xFFFFFFFFU, (UINT32)AUDIO_BAR0_BASE | 0x4U, L"Audio BAR0 MMIO (64-bit type)");
  CHECK32(Audio->Io, 0x14, 0xFFFFFFFFU, 0, L"Audio BAR1 upper dword");
  CHECK32(Bridge->Io, CFG_IO_WINDOW, 0x0000FFFFU, BRIDGE_IO_WINDOW, L"Bridge I/O window");
  CHECK32(Bridge->Io, CFG_IO_UPPER, 0xFFFFFFFFU, BRIDGE_IO_UPPER, L"Bridge I/O upper");
  CHECK32(Bridge->Io, CFG_MEM_WINDOW, 0xFFFFFFFFU, BRIDGE_MEM_WINDOW, L"Bridge memory window");
  CHECK32(Bridge->Io, CFG_PREF_WINDOW, 0xFFF1FFF1U, BRIDGE_PREF_WINDOW, L"Bridge prefetch window");
  CHECK32(Bridge->Io, CFG_PREF_BASE_UPPER, 0xFFFFFFFFU, BRIDGE_PREF_BASE_HI, L"Bridge pref base upper");
  CHECK32(Bridge->Io, CFG_PREF_LIMIT_UPPER, 0xFFFFFFFFU, BRIDGE_PREF_LIMIT_HI, L"Bridge pref limit upper");
  S = MapRead16(Bridge->Io, CFG_COMMAND, &BridgeCommand);
  if (EFI_ERROR(S) || (BridgeCommand & 0x0003U) != 0x0003U) return EFI_DEVICE_ERROR;
  S = MapRead32(Bridge->Io, CFG_BUS_NUMBERS, &Buses);
  if (EFI_ERROR(S) || (Buses & 0x00FFFFFFU) != BRIDGE_BUSES) return EFI_DEVICE_ERROR;
  Bar1LogPrint(L"MAP VERIFY Root Port 3 bus numbers got=%08x expected=%08x %s\n",
               Buses, BRIDGE_BUSES, L"PASS");
#undef CHECK32
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
MapRollback(MAP_PCI *Gpu, MAP_PCI *Audio, MAP_PCI *Bridge,
            UINTN RebarOff, MAP_SNAPSHOT *S)
{
  EFI_STATUS R = EFI_SUCCESS;
#define TRY(X) do { if (EFI_ERROR(X)) R = EFI_DEVICE_ERROR; } while (0)
  TRY(MapWrite16(Bridge->Io, CFG_COMMAND, (UINT16)(S->BridgeCommand & ~0x0003U)));
  TRY(MapWrite16(Gpu->Io, CFG_COMMAND, (UINT16)(S->GpuCommand & ~PCI_COMMAND_DECODE)));
  TRY(MapWrite16(Audio->Io, CFG_COMMAND, (UINT16)(S->AudioCommand & ~PCI_COMMAND_MEMORY)));
  TRY(MapWrite32(Gpu->Io, RebarOff, S->RebarControl));
  TRY(MapWrite32(Gpu->Io, 0x14, S->Bar0Hi)); TRY(MapWrite32(Gpu->Io, 0x10, S->Bar0Lo));
  TRY(MapWrite32(Gpu->Io, 0x1C, S->Bar2Hi)); TRY(MapWrite32(Gpu->Io, 0x18, S->Bar2Lo));
  TRY(MapWrite32(Gpu->Io, 0x20, S->Bar4)); TRY(MapWrite32(Gpu->Io, 0x24, S->Bar5));
  TRY(MapWrite32(Audio->Io, 0x14, S->AudioBar0Hi));
  TRY(MapWrite32(Audio->Io, 0x10, S->AudioBar0));
  TRY(MapWrite32(Bridge->Io, CFG_IO_UPPER, S->IoUpper));
  TRY(MapWrite32(Bridge->Io, CFG_IO_WINDOW, S->IoWindow));
  TRY(MapWrite32(Bridge->Io, CFG_MEM_WINDOW, S->MemWindow));
  TRY(MapWrite32(Bridge->Io, CFG_PREF_BASE_UPPER, S->PrefBaseHi));
  TRY(MapWrite32(Bridge->Io, CFG_PREF_LIMIT_UPPER, S->PrefLimitHi));
  TRY(MapWrite32(Bridge->Io, CFG_PREF_WINDOW, S->PrefWindow));
  TRY(MapWrite16(Bridge->Io, CFG_COMMAND, S->BridgeCommand));
  TRY(MapWrite16(Audio->Io, CFG_COMMAND, S->AudioCommand));
  TRY(MapWrite16(Gpu->Io, CFG_COMMAND, S->GpuCommand));
#undef TRY
  return R;
}

EFI_STATUS EFIAPI
RunAmdLinuxMapTransaction(IN EFI_HANDLE ImageHandle)
{
  EFI_STATUS Status, Rollback;
  MAP_PCI Gpu, Audio, Bridge;
  MAP_SNAPSHOT Old;
  UINTN RebarOff;
  UINT32 RebarCap, RebarCtrl, NewCtrl, Buses;
  BOOLEAN Changed = FALSE, AlreadyTarget = FALSE;
  BOOLEAN GopCaptured = FALSE;
  AMD_GOP_FRAMEBUFFER_CONTEXT GopContext;
  EFI_STATUS GopStatus;
  EFI_PHYSICAL_ADDRESS OldBar0Base;
  UINT64 OldBar0Size;
  UINT32 OldBar0Selector;

  ZeroMem(&Gpu, sizeof(Gpu)); ZeroMem(&Audio, sizeof(Audio));
  ZeroMem(&Bridge, sizeof(Bridge)); ZeroMem(&Old, sizeof(Old));
  ZeroMem(&GopContext, sizeof(GopContext));
  Bar1LogPrint(L"\n=== T7500 LINUX PCI RESOURCE MAP EMULATION ===\n");
  Bar1LogPrint(L"Scope: 00:03.0 -> 03:00.0 RX 570 + 03:00.1 HDMI audio only\n");

  Status = MapFindFunction(ImageHandle, 0, 3, 0, &Bridge); if (EFI_ERROR(Status)) goto Done;
  Status = MapFindFunction(ImageHandle, 3, 0, 0, &Gpu); if (EFI_ERROR(Status)) goto Done;
  Status = MapFindFunction(ImageHandle, 3, 0, 1, &Audio); if (EFI_ERROR(Status)) goto Done;
  if (EFI_ERROR(MapCheckId(&Bridge, 0x8086, 0x340A)) ||
      EFI_ERROR(MapCheckId(&Gpu, 0x1002, 0x67DF)) ||
      EFI_ERROR(MapCheckId(&Audio, 0x1002, 0xAAF0))) {
    Status = EFI_UNSUPPORTED; goto Done;
  }
  Status = MapRead32(Bridge.Io, CFG_BUS_NUMBERS, &Buses);
  if (EFI_ERROR(Status) || (Buses & 0x00FFFFFFU) != BRIDGE_BUSES) {
    Status = EFI_UNSUPPORTED; goto Done;
  }
  Status = MapFindRebar(&Gpu, &RebarOff, &RebarCap, &RebarCtrl);
  if (EFI_ERROR(Status)) goto Done;
  if (((RebarCap >> 4) & (1U << REBAR_SIZE_4G)) == 0 ||
      (RebarCtrl & REBAR_BAR_MASK) != 0) {
    Status = EFI_UNSUPPORTED; goto Done;
  }

  Status = MapSnapshot(&Gpu, &Audio, &Bridge, RebarOff, &Old);
  if (EFI_ERROR(Status)) goto Done;
  AlreadyTarget =
    ((Old.RebarControl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK) == REBAR_SIZE_4G &&
    Old.Bar0Lo == 0x0000000CU && Old.Bar0Hi == 3 &&
    Old.Bar2Lo == 0x0000000CU && Old.Bar2Hi == 4 &&
    Old.Bar4 == GPU_BAR4_IO && Old.Bar5 == (UINT32)GPU_BAR5_BASE &&
    Old.AudioBar0 == ((UINT32)AUDIO_BAR0_BASE | 0x4U) && Old.AudioBar0Hi == 0 &&
    Old.IoWindow == BRIDGE_IO_WINDOW && Old.IoUpper == BRIDGE_IO_UPPER &&
    Old.MemWindow == BRIDGE_MEM_WINDOW && Old.PrefWindow == BRIDGE_PREF_WINDOW &&
    Old.PrefBaseHi == BRIDGE_PREF_BASE_HI && Old.PrefLimitHi == BRIDGE_PREF_LIMIT_HI;
  if (AlreadyTarget) {
    Status = MapVerify(&Gpu, &Audio, &Bridge, RebarOff, Old.RebarControl);
    if (EFI_ERROR(Status)) goto Done;
    GopStatus = VerifyAmdGopFramebuffer(
                  ImageHandle, Gpu.Handle, GPU_BAR0_BASE, GPU_BAR0_SIZE);
    if (GopStatus == EFI_NOT_FOUND) {
      Bar1LogEvent(L"No RX 570 GOP instance is present; PCI map is already at target");
    } else if (EFI_ERROR(GopStatus)) {
      Status = GopStatus;
      goto Done;
    }
    Bar1LogPrint(L"Target Linux resource map already present; no PCI writes required.\n");
    goto Done;
  }

  // Emit the complete pre-write snapshot before evaluating the strict baseline.
  // This makes a safe abort actionable: the next run identifies the exact
  // register that differs, without relaxing the baseline guard or writing PCI config.
  Bar1LogPrint(L"BASELINE SNAPSHOT (read-only): ReBAR cap offset=%03x cap=%08x control=%08x\\n",
               RebarOff - 4, RebarCap, Old.RebarControl);
  Bar1LogPrint(L"  GPU BAR0=%08x:%08x BAR2=%08x:%08x BAR4=%08x BAR5=%08x\\n",
               Old.Bar0Hi, Old.Bar0Lo, Old.Bar2Hi, Old.Bar2Lo, Old.Bar4, Old.Bar5);
  Bar1LogPrint(L"  AUDIO BAR0=%08x BAR1-high=%08x\\n", Old.AudioBar0, Old.AudioBar0Hi);
  Bar1LogPrint(L"  RP3 I/O=%08x I/O-upper=%08x MEM=%08x PREF=%08x PREF-base-hi=%08x PREF-limit-hi=%08x\\n",
               Old.IoWindow, Old.IoUpper, Old.MemWindow, Old.PrefWindow,
               Old.PrefBaseHi, Old.PrefLimitHi);
  Bar1LogPrint(L"  COMMAND GPU=%04x AUDIO=%04x RP3=%04x BUSES=%08x\\n",
               Old.GpuCommand, Old.AudioCommand, Old.BridgeCommand, Buses);

  // Validate BAR types, not firmware-assigned addresses. The slot-2 firmware
  // baseline has not yet been captured without Linux overrides, so accept only
  // known BAR formats and preserve every original register for rollback.
  if ((Old.Bar0Lo & 0x0FU) != 0x0CU ||
      (Old.Bar2Lo & 0x0FU) != 0x0CU ||
      (Old.Bar4 & 0x03U) != 0x01U ||
      (Old.Bar5 & 0x0FU) != 0 ||
      (Old.AudioBar0 & 0x0FU) != 0x04U ||
      ((Old.RebarControl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK) > REBAR_SIZE_4G ||
      (Old.BridgeCommand & 0x0003U) != 0x0003U) {
    Bar1LogPrint(L"ABORT: unexpected BAR type, ReBAR selector, or disabled bridge forwarding. No writes made.\n");
    Status = EFI_COMPROMISED_DATA; goto Done;
  }
  OldBar0Selector = (Old.RebarControl >> REBAR_SIZE_SHIFT) & REBAR_SIZE_MASK;
  if (OldBar0Selector > REBAR_SIZE_4G) {
    Status = EFI_UNSUPPORTED;
    goto Done;
  }
  OldBar0Base = ((UINT64)Old.Bar0Hi << 32) |
                ((UINT64)Old.Bar0Lo & 0xFFFFFFF0ULL);
  OldBar0Size = ((UINT64)1) << (20 + OldBar0Selector);
  GopStatus = CaptureAmdGopFramebuffer(
                ImageHandle, Gpu.Handle, OldBar0Base, OldBar0Size, &GopContext);
  if (!EFI_ERROR(GopStatus)) {
    GopCaptured = TRUE;
    Bar1LogEvent(L"RX 570 GOP framebuffer captured before BAR0 relocation");
  } else if (GopStatus == EFI_NOT_FOUND) {
    Bar1LogEvent(L"No RX 570 GOP instance is present; proceeding without framebuffer descriptor relocation");
  } else {
    Bar1LogPrint(L"ABORT: RX 570 GOP exists but its framebuffer cannot be safely captured: %r\n",
                 GopStatus);
    Status = GopStatus;
    goto Done;
  }
  Bar1LogPrint(L"BAR types validated; firmware BAR addresses are captured dynamically for rollback.\n");
  Bar1LogPrint(L"Target: RP3 I/O D000-DFFF; NP DC000000-DC0FFFFF; PREF 300000000-47FFFFFFF.\n");
  Bar1LogPrint(L"Target BARs: GPU BAR0 4GiB@300000000 BAR2 2MiB@400000000 BAR4 DC00 BAR5 DC000000; audio BAR0 DC040000.\n");

  // Quiesce both endpoints and disable bridge forwarding before moving BARs.
  Changed = TRUE; // A failed config write can still leave hardware partially changed.
  Status = MapWrite16(Gpu.Io, CFG_COMMAND, (UINT16)(Old.GpuCommand & ~PCI_COMMAND_DECODE));
  if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite16(Audio.Io, CFG_COMMAND, (UINT16)(Old.AudioCommand & ~PCI_COMMAND_MEMORY));
  if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite16(Bridge.Io, CFG_COMMAND, (UINT16)(Old.BridgeCommand & ~0x0003U));
  if (EFI_ERROR(Status)) goto Rollback;
  {
    UINT16 CommandCheck;
    Status = MapRead16(Gpu.Io, CFG_COMMAND, &CommandCheck);
    if (EFI_ERROR(Status) || (CommandCheck & PCI_COMMAND_DECODE) != 0) {
      Status = EFI_DEVICE_ERROR; goto Rollback;
    }
    Status = MapRead16(Audio.Io, CFG_COMMAND, &CommandCheck);
    if (EFI_ERROR(Status) || (CommandCheck & PCI_COMMAND_MEMORY) != 0) {
      Status = EFI_DEVICE_ERROR; goto Rollback;
    }
    Status = MapRead16(Bridge.Io, CFG_COMMAND, &CommandCheck);
    if (EFI_ERROR(Status) || (CommandCheck & 0x0003U) != 0) {
      Status = EFI_DEVICE_ERROR; goto Rollback;
    }
  }

  // ReBAR selector 12 is 4 GiB. Preserve all other control bits.
  NewCtrl = (Old.RebarControl & ~(REBAR_SIZE_MASK << REBAR_SIZE_SHIFT)) |
            (REBAR_SIZE_4G << REBAR_SIZE_SHIFT);
  Status = MapWrite32(Gpu.Io, RebarOff, NewCtrl); if (EFI_ERROR(Status)) goto Rollback;

  // Move the two 64-bit prefetchable BARs, preserving their attribute nibble.
  Status = MapWrite32(Gpu.Io, 0x14, 3); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Gpu.Io, 0x10, 0x0000000C); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Gpu.Io, 0x1C, 4); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Gpu.Io, 0x18, 0x0000000C); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Gpu.Io, 0x20, GPU_BAR4_IO); if (EFI_ERROR(Status)) goto Rollback;

  // Move BAR4 and non-prefetchable endpoint apertures into RP3's windows.
  Status = MapWrite32(Gpu.Io, 0x24, (UINT32)GPU_BAR5_BASE); if (EFI_ERROR(Status)) goto Rollback;
  // Audio BAR0 is a 64-bit non-prefetchable BAR (attribute nibble 0x4);
  // BAR1 is its upper dword and must be programmed as part of the pair.
  Status = MapWrite32(Audio.Io, 0x14, 0); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Audio.Io, 0x10, (UINT32)AUDIO_BAR0_BASE | 0x4U); if (EFI_ERROR(Status)) goto Rollback;

  // Program only Root Port 3. Keep I/O upper dwords explicit for auditability.
  // Linux's resource file places the 1-MiB non-prefetchable bridge window at
  // DC000000-DC0FFFFF (register encoding DC00DC00), containing BAR5 and audio.
  Status = MapWrite32(Bridge.Io, CFG_IO_UPPER, BRIDGE_IO_UPPER); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Bridge.Io, CFG_IO_WINDOW, BRIDGE_IO_WINDOW); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Bridge.Io, CFG_MEM_WINDOW, BRIDGE_MEM_WINDOW); if (EFI_ERROR(Status)) goto Rollback;
  // For 0x300000000..0x47fffffff, low limit bits [31:20] are 0x7FF.
  // Both base and limit type bits must indicate a 64-bit prefetch window.
  Status = MapWrite32(Bridge.Io, CFG_PREF_BASE_UPPER, BRIDGE_PREF_BASE_HI); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Bridge.Io, CFG_PREF_LIMIT_UPPER, BRIDGE_PREF_LIMIT_HI); if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite32(Bridge.Io, CFG_PREF_WINDOW, BRIDGE_PREF_WINDOW); if (EFI_ERROR(Status)) goto Rollback;

  Status = MapWrite16(Bridge.Io, CFG_COMMAND, Old.BridgeCommand);
  if (EFI_ERROR(Status)) goto Rollback;
  Status = MapVerify(&Gpu, &Audio, &Bridge, RebarOff, NewCtrl);
  if (EFI_ERROR(Status)) goto Rollback;

  // Re-enable endpoint memory decoding only after every BAR and bridge window
  // has passed read-back verification.
  Status = MapWrite16(Audio.Io, CFG_COMMAND, Old.AudioCommand);
  if (EFI_ERROR(Status)) goto Rollback;
  Status = MapWrite16(Gpu.Io, CFG_COMMAND, Old.GpuCommand);
  if (EFI_ERROR(Status)) goto Rollback;
  {
    UINT16 CommandCheck;
    Status = MapRead16(Audio.Io, CFG_COMMAND, &CommandCheck);
    if (EFI_ERROR(Status) || CommandCheck != Old.AudioCommand) {
      Status = EFI_DEVICE_ERROR; goto Rollback;
    }
    Status = MapRead16(Gpu.Io, CFG_COMMAND, &CommandCheck);
    if (EFI_ERROR(Status) || CommandCheck != Old.GpuCommand) {
      Status = EFI_DEVICE_ERROR; goto Rollback;
    }
  }
  if (GopCaptured) {
    GopStatus = RelocateAmdGopFramebuffer(
                  &GopContext, GPU_BAR0_BASE, GPU_BAR0_SIZE);
    Bar1LogStatus(L"RX 570 same-offset GOP framebuffer relocation", GopStatus);
    if (EFI_ERROR(GopStatus)) {
      Bar1LogPrint(L"ERROR: GOP framebuffer could not be relocated/tested in the new BAR0; rolling PCI map back and suppressing Windows handoff.\n");
      Status = GopStatus;
      goto Rollback;
    }
  }
  Bar1LogPrint(L"PASS: Linux-equivalent Root Port 3 + RX 570 + HDMI audio map programmed and read back.\n");
  Bar1LogPrint(L"NOTE: ACPI _CRS and Clover root-bridge descriptors are not changed by this transaction.\n");
  Status = EFI_SUCCESS;
  goto Done;

Rollback:
  Bar1LogPrint(L"TRANSACTION FAILED (%r); restoring captured endpoint BARs, bridge windows and command registers.\n", Status);
  if (Changed) {
    Rollback = MapRollback(&Gpu, &Audio, &Bridge, RebarOff, &Old);
    if (EFI_ERROR(Rollback)) {
      Bar1LogPrint(L"ROLLBACK FAILED. Do not chainboot; power-cycle and inspect PCI state.\n");
      Status = EFI_ABORTED;
    } else {
      Bar1LogPrint(L"Rollback completed.\n");
      if (GopCaptured) {
        GopStatus = RestoreAmdGopFramebuffer(&GopContext);
        Bar1LogStatus(L"Restore original GOP framebuffer descriptor after PCI rollback", GopStatus);
        if (EFI_ERROR(GopStatus)) Status = EFI_ABORTED;
      }
    }
  }
Done:
  if (GopCaptured) {
    ReleaseAmdGopFramebufferContext(&GopContext);
  }
  MapCloseFunction(ImageHandle, &Audio);
  MapCloseFunction(ImageHandle, &Gpu);
  MapCloseFunction(ImageHandle, &Bridge);
  return Status;
}
