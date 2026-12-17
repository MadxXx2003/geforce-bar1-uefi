// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * RX 570 VBE-backed GOP driver for the Dell T7500 Clover environment.
 *
 * This driver deliberately binds only to 0000:04:00.0 and only after BAR0
 * has been relocated to 0x300000000. Clover may load the image before the
 * remap; Supported() declines the controller until the remap application
 * calls ConnectController() again.
 */
#include <Uefi.h>
#include <Base.h>
#include <Protocol/PciIo.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/DriverBinding.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>

#define RX_VENDOR       0x1002
#define RX_DEVICE       0x67DF
#define RX_BUS          4
#define RX_DEV          0
#define RX_FUNC         0
#define RX_BAR0         0x10
#define RX_BAR0_BASE    0x0000000300000000ULL
#define RX_BAR0_SIZE    0x0000000100000000ULL
#define RX_OLD_LFB      0x00000000E0000000ULL
#define RX_OLD_SIZE     0x10000000ULL
#define VBE_INT10       0x10
#define VBE_OK          0x004F
#define VBE_INFO        0x4F00
#define VBE_MODE_INFO   0x4F01
#define VBE_SET_MODE    0x4F02
#define VBE_LFB_FLAG    0x4000
#define VBE_MAX_MODES   64
#define LOW_MEM_MAX     0x000FFFFFULL
#define GOP_SIGNATURE   SIGNATURE_32('R','X','G','P')

#pragma pack(1)
typedef struct {
  CHAR8 Signature[4];
  UINT16 Version;
  UINT32 OemStringPtr;
  UINT32 Capabilities;
  UINT32 VideoModePtr;
  UINT16 TotalMemory;
  UINT8 Reserved[492];
} RX_VBE_INFO;

typedef struct {
  UINT16 ModeAttributes;
  UINT8 WinAAttributes, WinBAttributes;
  UINT16 WinGranularity, WinSize, WinASegment, WinBSegment;
  UINT32 WindowFunction;
  UINT16 BytesPerScanLine, XResolution, YResolution;
  UINT8 XCharSize, YCharSize, NumberOfPlanes, BitsPerPixel;
  UINT8 NumberOfBanks, MemoryModel, BankSize, NumberOfImagePages, Reserved1;
  UINT8 RedMaskSize, RedFieldPosition, GreenMaskSize, GreenFieldPosition;
  UINT8 BlueMaskSize, BlueFieldPosition, ReservedMaskSize, ReservedFieldPosition;
  UINT8 DirectColorModeInfo;
  UINT32 PhysBasePtr, OffScreenMemOffset;
  UINT16 OffScreenMemSize, LinBytesPerScanLine;
  UINT8 BnkNumberOfImagePages, LinNumberOfImagePages;
  UINT8 LinRedMaskSize, LinRedFieldPosition, LinGreenMaskSize, LinGreenFieldPosition;
  UINT8 LinBlueMaskSize, LinBlueFieldPosition, LinReservedMaskSize, LinReservedFieldPosition;
  UINT32 MaxPixelClock;
  UINT8 Pad[190];
} RX_VBE_MODE_INFO;
#pragma pack()

typedef struct {
  UINT16 VbeMode;
  UINT32 Pitch;
  UINT32 Width;
  UINT32 Height;
  UINT64 FrameBuffer;
  UINT64 FrameBufferSize;
  EFI_GRAPHICS_OUTPUT_MODE_INFORMATION Info;
} RX_GOP_MODE;

typedef struct {
  UINT32 Signature;
  EFI_HANDLE Controller;
  EFI_PCI_IO_PROTOCOL *PciIo;
  EFI_GRAPHICS_OUTPUT_PROTOCOL Gop;
  EFI_GRAPHICS_OUTPUT_PROTOCOL_MODE GopMode;
  RX_GOP_MODE Modes[VBE_MAX_MODES];
  UINTN ModeCount;
  RX_GOP_MODE *Current;
} RX_GOP_PRIVATE;

#define RX_PRIVATE_FROM_GOP(a) BASE_CR(a, RX_GOP_PRIVATE, Gop)

STATIC EFI_DRIVER_BINDING_PROTOCOL mBinding;

#define RX_GOP_DRIVER_MARKER_SIGNATURE SIGNATURE_32('R','X','M','K')
#define RX_GOP_DRIVER_MARKER_GUID \
  { 0xA5D7B2E1, 0x9C43, 0x4A61, { 0x8F, 0x20, 0x57, 0x00, 0xA1, 0x1C, 0xE0, 0x01 } }

typedef VOID (EFIAPI *RX_GOP_LOG)(IN CONST CHAR16 *Message);

typedef struct {
  UINT32 Signature;
  EFI_DRIVER_BINDING_PROTOCOL *Binding;
  RX_GOP_LOG Log;
} RX_GOP_DRIVER_MARKER;

#define GOP_TRACE(m) do { if (mRxGopDriverMarker.Log != NULL) mRxGopDriverMarker.Log((m)); } while (0)

STATIC EFI_GUID mRxGopDriverMarkerGuid = RX_GOP_DRIVER_MARKER_GUID;
STATIC RX_GOP_DRIVER_MARKER mRxGopDriverMarker;

STATIC EFI_STATUS
AllocLow(UINTN Size, EFI_PHYSICAL_ADDRESS *Address, UINTN *Pages)
{
  EFI_PHYSICAL_ADDRESS Max;
  if (Size == 0 || Address == NULL || Pages == NULL) return EFI_INVALID_PARAMETER;
  *Pages = EFI_SIZE_TO_PAGES(Size);
  Max = LOW_MEM_MAX;
  {
    EFI_STATUS Status;
    Status = gBS->AllocatePages(AllocateMaxAddress, EfiACPIMemoryNVS, *Pages, &Max);
    if (!EFI_ERROR(Status)) *Address = Max;
    return Status;
  }
}

STATIC VOID
FreeLow(EFI_PHYSICAL_ADDRESS Address, UINTN Pages)
{
  if (Address != 0 && Pages != 0) gBS->FreePages(Address, Pages);
}

/* One isolated real-mode INT 10h call. All transfer buffers remain < 1 MiB. */
STATIC EFI_STATUS
VbeCall(UINT16 Function, UINT16 Cx, UINT16 Bx, VOID *Buffer, UINTN BufferSize)
{
  EFI_STATUS Status;
  EFI_PHYSICAL_ADDRESS ThunkAddress = 0, StubAddress = 0, DataAddress = 0;
  UINTN ThunkPages = 0, StubPages = 0, DataPages = 0;
  UINT32 RealSize = 0, ExtraStack = 0;
  THUNK_CONTEXT Thunk;
  IA32_REGISTER_SET State;
  UINT8 *Stub;
  UINTN Stack;
  UINTN SavedFlags;

  SetMem(&Thunk, sizeof(Thunk), 0);
  GOP_TRACE(L"VBE: entering VbeCall");
  Status = AllocLow(BufferSize < 512 ? 512 : BufferSize, &DataAddress, &DataPages);
  if (EFI_ERROR(Status)) goto Done;
  if (Buffer != NULL && BufferSize != 0)
    CopyMem((VOID *)(UINTN)DataAddress, Buffer, BufferSize);

  AsmGetThunk16Properties(&RealSize, &ExtraStack);
  if (RealSize == 0 || ExtraStack > MAX_UINT32 - RealSize - 64) {
    Status = EFI_UNSUPPORTED;
    goto Done;
  }
  Status = AllocLow((UINTN)RealSize + ExtraStack + 64, &ThunkAddress, &ThunkPages);
  if (EFI_ERROR(Status)) goto Done;
  Thunk.RealModeBuffer = (VOID *)(UINTN)ThunkAddress;
  Thunk.RealModeBufferSize = (UINT32)(ThunkPages * EFI_PAGE_SIZE);
  Thunk.ThunkAttributes = THUNK_ATTRIBUTE_BIG_REAL_MODE |
                          THUNK_ATTRIBUTE_DISABLE_A20_MASK_INT_15;
  AsmPrepareThunk16(&Thunk);

  Status = AllocLow(EFI_PAGE_SIZE, &StubAddress, &StubPages);
  if (EFI_ERROR(Status)) goto Done;
  Stub = (UINT8 *)(UINTN)StubAddress;
  SetMem(Stub, EFI_PAGE_SIZE, 0x90);
  Stub[0] = 0xCD;
  Stub[1] = VBE_INT10;
  Stub[2] = 0xCB;

  SetMem(&State, sizeof(State), 0);
  State.E.EAX = Function;
  State.E.ECX = Cx;
  State.E.EBX = Bx;
  if (DataAddress != 0) {
    State.E.ES = (UINT16)(DataAddress >> 4);
    State.E.EDI = (UINT32)(DataAddress & 0x0F);
  }
  State.E.EFLAGS.UintN = 0x3002;
  State.E.CS = (UINT16)(StubAddress >> 4);
  State.E.Eip = (UINT16)(StubAddress & 0x0F);
  Stack = (UINTN)Thunk.RealModeBuffer + Thunk.RealModeBufferSize - sizeof(UINT16);
  State.E.SS = (UINT16)(((Stack >> 16) << 12) & 0xFFFF);
  State.E.ESP = (UINT16)(Stack & 0xFFFF);
  Thunk.RealModeState = &State;

  SavedFlags = AsmReadEflags();
  GOP_TRACE(L"VBE: entering AsmThunk16");
  DisableInterrupts();
  AsmThunk16(&Thunk);
  if ((SavedFlags & 0x200) != 0) EnableInterrupts();
  GOP_TRACE(L"VBE: AsmThunk16 returned");

  if ((State.E.EFLAGS.Bits.CF != 0) || (State.E.EAX & 0xFFFF) != VBE_OK) {
    Status = EFI_DEVICE_ERROR;
    goto Done;
  }
  if (Buffer != NULL && BufferSize != 0)
    CopyMem(Buffer, (VOID *)(UINTN)DataAddress, BufferSize);
  Status = EFI_SUCCESS;

Done:
  FreeLow(StubAddress, StubPages);
  FreeLow(ThunkAddress, ThunkPages);
  FreeLow(DataAddress, DataPages);
  return Status;
}

STATIC EFI_STATUS
ReadModeInfo(UINT16 Mode, RX_VBE_MODE_INFO *Info)
{
  SetMem(Info, sizeof(*Info), 0);
  return VbeCall(VBE_MODE_INFO, Mode, 0, Info, sizeof(*Info));
}

STATIC EFI_STATUS
BuildModes(RX_GOP_PRIVATE *Private)
{
  EFI_STATUS Status;
  RX_VBE_INFO Vbe;
  RX_VBE_MODE_INFO Mi;
  UINT16 Mode;
  UINT64 ListAddress;
  UINTN I;
  UINT32 Pitch;
  UINT64 Fb, FbSize;

  SetMem(&Vbe, sizeof(Vbe), 0);
  CopyMem(Vbe.Signature, "VBE2", 4);
  Status = VbeCall(VBE_INFO, 0, 0, &Vbe, sizeof(Vbe));
  if (EFI_ERROR(Status) || CompareMem(Vbe.Signature, "VESA", 4) != 0 ||
      Vbe.Version < 0x0200 || Vbe.VideoModePtr == 0)
    return EFI_UNSUPPORTED;

  ListAddress = ((UINT64)(Vbe.VideoModePtr >> 16) << 4) +
                (UINT64)(Vbe.VideoModePtr & 0xFFFF);
  if (ListAddress >= 0x100000 ||
      ListAddress + 128 * sizeof(UINT16) > 0x100000)
    return EFI_COMPROMISED_DATA;

  Private->ModeCount = 0;
  for (I = 0; I < 128 && Private->ModeCount < VBE_MAX_MODES; ++I) {
    Mode = ((volatile UINT16 *)(UINTN)ListAddress)[I];
    if (Mode == 0xFFFF) break;
    Status = ReadModeInfo(Mode, &Mi);
    if (EFI_ERROR(Status)) continue;

    if ((Mi.ModeAttributes & 0x0091) != 0x0091 ||
        Mi.MemoryModel != 6 || Mi.BitsPerPixel != 32 ||
        Mi.XResolution == 0 || Mi.YResolution == 0 ||
        Mi.PhysBasePtr == 0)
      continue;

    Pitch = (Vbe.Version >= 0x0300 && Mi.LinBytesPerScanLine != 0)
              ? Mi.LinBytesPerScanLine : Mi.BytesPerScanLine;
    if (Pitch < Mi.XResolution * 4 ||
        Mi.YResolution > MAX_UINT64 / Pitch)
      continue;
    FbSize = (UINT64)Pitch * Mi.YResolution;
    Fb = Mi.PhysBasePtr;
    if (Fb >= RX_OLD_LFB && Fb < RX_OLD_LFB + RX_OLD_SIZE)
      Fb = RX_BAR0_BASE + (Fb - RX_OLD_LFB);
    if (Fb < RX_BAR0_BASE || Fb >= RX_BAR0_BASE + RX_BAR0_SIZE ||
        FbSize > RX_BAR0_BASE + RX_BAR0_SIZE - Fb)
      continue;

    /* Prefer VBE 3.0 linear masks; fall back to the legacy masks if absent. */
    {
      UINT8 RSize = Mi.LinRedMaskSize ? Mi.LinRedMaskSize : Mi.RedMaskSize;
      UINT8 RPos  = Mi.LinRedMaskSize ? Mi.LinRedFieldPosition : Mi.RedFieldPosition;
      UINT8 GSize = Mi.LinGreenMaskSize ? Mi.LinGreenMaskSize : Mi.GreenMaskSize;
      UINT8 GPos  = Mi.LinGreenMaskSize ? Mi.LinGreenFieldPosition : Mi.GreenFieldPosition;
      UINT8 BSize = Mi.LinBlueMaskSize ? Mi.LinBlueMaskSize : Mi.BlueMaskSize;
      UINT8 BPos  = Mi.LinBlueMaskSize ? Mi.LinBlueFieldPosition : Mi.BlueFieldPosition;
      if (RSize != 8 || RPos != 16 || GSize != 8 || GPos != 8 ||
          BSize != 8 || BPos != 0)
        continue;
    }

    RX_GOP_MODE *M = &Private->Modes[Private->ModeCount++];
    SetMem(M, sizeof(*M), 0);
    M->VbeMode = Mode;
    M->Pitch = Pitch;
    M->Width = Mi.XResolution;
    M->Height = Mi.YResolution;
    M->FrameBuffer = Fb;
    M->FrameBufferSize = FbSize;
    M->Info.Version = 0;
    M->Info.HorizontalResolution = Mi.XResolution;
    M->Info.VerticalResolution = Mi.YResolution;
    M->Info.PixelFormat = PixelBlueGreenRedReserved8BitPerColor;
    M->Info.PixelsPerScanLine = Pitch / 4;
  }
  return Private->ModeCount != 0 ? EFI_SUCCESS : EFI_NOT_FOUND;
}

STATIC EFI_STATUS EFIAPI
GopQueryMode(EFI_GRAPHICS_OUTPUT_PROTOCOL *This, UINT32 ModeNumber,
             UINTN *SizeOfInfo, EFI_GRAPHICS_OUTPUT_MODE_INFORMATION **Info)
{
  RX_GOP_PRIVATE *P;
  if (This == NULL || SizeOfInfo == NULL || Info == NULL) return EFI_INVALID_PARAMETER;
  P = RX_PRIVATE_FROM_GOP(This);
  if (ModeNumber >= P->ModeCount) return EFI_INVALID_PARAMETER;
  *Info = AllocateCopyPool(sizeof(EFI_GRAPHICS_OUTPUT_MODE_INFORMATION),
                           &P->Modes[ModeNumber].Info);
  if (*Info == NULL) return EFI_OUT_OF_RESOURCES;
  *SizeOfInfo = sizeof(EFI_GRAPHICS_OUTPUT_MODE_INFORMATION);
  return EFI_SUCCESS;
}

STATIC EFI_STATUS EFIAPI
GopSetMode(EFI_GRAPHICS_OUTPUT_PROTOCOL *This, UINT32 ModeNumber)
{
  RX_GOP_PRIVATE *P;
  RX_GOP_MODE *M;
  EFI_STATUS Status;
  if (This == NULL) return EFI_INVALID_PARAMETER;
  P = RX_PRIVATE_FROM_GOP(This);
  if (ModeNumber >= P->ModeCount) return EFI_UNSUPPORTED;
  M = &P->Modes[ModeNumber];
  Status = VbeCall(VBE_SET_MODE, 0, (UINT16)(M->VbeMode | VBE_LFB_FLAG), NULL, 0);
  if (EFI_ERROR(Status)) return Status;
  P->Current = M;
  P->GopMode.Mode = ModeNumber;
  P->GopMode.Info = &M->Info;
  P->GopMode.SizeOfInfo = sizeof(M->Info);
  P->GopMode.FrameBufferBase = M->FrameBuffer;
  P->GopMode.FrameBufferSize = (UINTN)M->FrameBufferSize;
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
CheckRect(RX_GOP_MODE *M, UINTN X, UINTN Y, UINTN W, UINTN H)
{
  if (W == 0 || H == 0 || X > M->Width || Y > M->Height ||
      W > M->Width - X || H > M->Height - Y)
    return EFI_INVALID_PARAMETER;
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
ReadPixels(RX_GOP_PRIVATE *P, RX_GOP_MODE *M, UINTN X, UINTN Y,
           UINTN Width, UINTN Height, EFI_GRAPHICS_OUTPUT_BLT_PIXEL *Buffer,
           UINTN Delta)
{
  UINTN Row;
  UINT64 Offset;
  EFI_STATUS Status;
  for (Row = 0; Row < Height; ++Row) {
    Offset = M->FrameBuffer + (UINT64)(Y + Row) * M->Pitch + (UINT64)X * 4;
    Status = P->PciIo->Mem.Read(P->PciIo, EfiPciIoWidthUint32,
                                EFI_PCI_IO_PASS_THROUGH_BAR,
                                Offset, Width, Buffer + Row * (Delta / 4));
    if (EFI_ERROR(Status)) return Status;
  }
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
WritePixels(RX_GOP_PRIVATE *P, RX_GOP_MODE *M, UINTN X, UINTN Y,
            UINTN Width, UINTN Height, EFI_GRAPHICS_OUTPUT_BLT_PIXEL *Buffer,
            UINTN Delta)
{
  UINTN Row;
  UINT64 Offset;
  EFI_STATUS Status;
  for (Row = 0; Row < Height; ++Row) {
    Offset = M->FrameBuffer + (UINT64)(Y + Row) * M->Pitch + (UINT64)X * 4;
    Status = P->PciIo->Mem.Write(P->PciIo, EfiPciIoWidthUint32,
                                 EFI_PCI_IO_PASS_THROUGH_BAR,
                                 Offset, Width, Buffer + Row * (Delta / 4));
    if (EFI_ERROR(Status)) return Status;
  }
  return EFI_SUCCESS;
}

STATIC EFI_STATUS EFIAPI
GopBlt(EFI_GRAPHICS_OUTPUT_PROTOCOL *This,
       EFI_GRAPHICS_OUTPUT_BLT_PIXEL *BltBuffer,
       EFI_GRAPHICS_OUTPUT_BLT_OPERATION Operation,
       UINTN SourceX, UINTN SourceY, UINTN DestinationX, UINTN DestinationY,
       UINTN Width, UINTN Height, UINTN Delta)
{
  RX_GOP_PRIVATE *P;
  RX_GOP_MODE *M;
  EFI_STATUS Status;
  UINTN Row, Start, End, Step;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *Temp;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL Fill;

  if (This == NULL || Operation >= EfiGraphicsOutputBltOperationMax)
    return EFI_INVALID_PARAMETER;
  P = RX_PRIVATE_FROM_GOP(This);
  M = P->Current;
  if (M == NULL) return EFI_NOT_READY;
  if ((Operation == EfiBltVideoToBltBuffer ||
       Operation == EfiBltBufferToVideo ||
       Operation == EfiBltVideoFill) && BltBuffer == NULL)
    return EFI_INVALID_PARAMETER;
  if (Delta == 0) Delta = Width * sizeof(*BltBuffer);
  if ((Delta & 3) != 0)
    return EFI_INVALID_PARAMETER;
  if (Operation == EfiBltVideoToBltBuffer &&
      (DestinationX > (MAX_UINTN / 4) ||
       Delta < (DestinationX + Width) * sizeof(*BltBuffer)))
    return EFI_INVALID_PARAMETER;
  if (Operation == EfiBltBufferToVideo &&
      (SourceX > (MAX_UINTN / 4) ||
       Delta < (SourceX + Width) * sizeof(*BltBuffer)))
    return EFI_INVALID_PARAMETER;
  if (Operation == EfiBltVideoFill && Delta < Width * sizeof(*BltBuffer))
    return EFI_INVALID_PARAMETER;

  if (Operation == EfiBltVideoToBltBuffer) {
    Status = CheckRect(M, SourceX, SourceY, Width, Height);
    if (EFI_ERROR(Status)) return Status;
    if (DestinationX > MAX_UINTN / 4 || DestinationY > MAX_UINTN / Delta)
      return EFI_INVALID_PARAMETER;
    return ReadPixels(P, M, SourceX, SourceY, Width, Height,
                      BltBuffer + DestinationY * (Delta / 4) + DestinationX, Delta);
  }

  Status = CheckRect(M, DestinationX, DestinationY, Width, Height);
  if (EFI_ERROR(Status)) return Status;
  if (Operation == EfiBltVideoFill) {
    Fill = *BltBuffer;
    Temp = AllocatePool(Width * sizeof(*Temp));
    if (Temp == NULL) return EFI_OUT_OF_RESOURCES;
    for (Row = 0; Row < Width; ++Row) Temp[Row] = Fill;
    for (Row = 0; Row < Height; ++Row) {
      Status = WritePixels(P, M, DestinationX, DestinationY + Row,
                           Width, 1, Temp, Width * 4);
      if (EFI_ERROR(Status)) break;
    }
    FreePool(Temp);
    return Status;
  }
  if (Operation == EfiBltBufferToVideo)
    return WritePixels(P, M, DestinationX, DestinationY, Width, Height,
                       BltBuffer + SourceY * (Delta / 4) + SourceX, Delta);

  if (Operation == EfiBltVideoToVideo) {
    Status = CheckRect(M, SourceX, SourceY, Width, Height);
    if (EFI_ERROR(Status)) return Status;
    Temp = AllocatePool(Width * sizeof(*Temp));
    if (Temp == NULL) return EFI_OUT_OF_RESOURCES;
    /* Choose row order to preserve vertically overlapping copies. */
    Start = 0; End = Height; Step = 1;
    if (DestinationY > SourceY && DestinationY < SourceY + Height) {
      Start = Height - 1; End = (UINTN)-1; Step = (UINTN)-1;
    }
    for (Row = Start; Row != End; Row += Step) {
      Status = ReadPixels(P, M, SourceX, SourceY + Row, Width, 1, Temp, Width * 4);
      if (EFI_ERROR(Status)) break;
      Status = WritePixels(P, M, DestinationX, DestinationY + Row, Width, 1, Temp, Width * 4);
      if (EFI_ERROR(Status)) break;
    }
    FreePool(Temp);
    return Status;
  }
  return EFI_UNSUPPORTED;
}

STATIC EFI_STATUS EFIAPI
DriverSupported(EFI_DRIVER_BINDING_PROTOCOL *This, EFI_HANDLE Controller,
                EFI_DEVICE_PATH_PROTOCOL *Remaining)
{
  EFI_STATUS Status;
  EFI_PCI_IO_PROTOCOL *Pci;
  UINTN Seg, Bus, Dev, Func;
  UINT32 Id, BarLo, BarHi;

  /*
   * Do not claim DevicePath BY_DRIVER here. This driver does not consume
   * DevicePath, and Clover's existing graphics stack may already own it.
   * The PCI I/O protocol is only sampled with GET_PROTOCOL in Supported().
   */
  GOP_TRACE(L"GOP Supported: enter");
  Status = gBS->OpenProtocol(Controller, &gEfiPciIoProtocolGuid, (VOID **)&Pci,
                             This->DriverBindingHandle, Controller,
                             EFI_OPEN_PROTOCOL_GET_PROTOCOL);
  if (EFI_ERROR(Status)) { GOP_TRACE(L"GOP Supported: OpenProtocol PCI I/O failed"); return Status; }
  GOP_TRACE(L"GOP Supported: PCI I/O opened");

  Status = Pci->GetLocation(Pci, &Seg, &Bus, &Dev, &Func);
  GOP_TRACE(L"GOP Supported: GetLocation returned");
  if (!EFI_ERROR(Status) && (Seg != 0 || Bus != RX_BUS || Dev != RX_DEV || Func != RX_FUNC))
    Status = EFI_UNSUPPORTED;
  if (!EFI_ERROR(Status)) {
    GOP_TRACE(L"GOP Supported: reading PCI vendor/device");
    Status = Pci->Pci.Read(Pci, EfiPciIoWidthUint32, 0, 1, &Id);
    GOP_TRACE(L"GOP Supported: vendor/device read returned");
  }
  if (!EFI_ERROR(Status) && ((UINT16)Id != RX_VENDOR || (UINT16)(Id >> 16) != RX_DEVICE))
    Status = EFI_UNSUPPORTED;
  if (!EFI_ERROR(Status)) {
    GOP_TRACE(L"GOP Supported: reading BAR0 low");
    Status = Pci->Pci.Read(Pci, EfiPciIoWidthUint32, RX_BAR0, 1, &BarLo);
    GOP_TRACE(L"GOP Supported: BAR0 low read returned");
  }
  if (!EFI_ERROR(Status)) {
    GOP_TRACE(L"GOP Supported: reading BAR0 high");
    Status = Pci->Pci.Read(Pci, EfiPciIoWidthUint32, RX_BAR0 + 4, 1, &BarHi);
    GOP_TRACE(L"GOP Supported: BAR0 high read returned");
  }
  if (!EFI_ERROR(Status) &&
      ((((UINT64)BarHi << 32) | (BarLo & 0xFFFFFFF0U)) != RX_BAR0_BASE))
    Status = EFI_UNSUPPORTED;

  gBS->CloseProtocol(Controller, &gEfiPciIoProtocolGuid,
                     This->DriverBindingHandle, Controller);
  GOP_TRACE(L"GOP Supported: exit");
  return Status;
}

STATIC EFI_STATUS EFIAPI
DriverStart(EFI_DRIVER_BINDING_PROTOCOL *This, EFI_HANDLE Controller,
            EFI_DEVICE_PATH_PROTOCOL *Remaining)
{
  EFI_STATUS Status;
  EFI_PCI_IO_PROTOCOL *Pci;
  RX_GOP_PRIVATE *P;
  UINT32 Command = 0;

  GOP_TRACE(L"GOP Start: enter");
  /*
   * GET_PROTOCOL is intentional: do not evict or contend with Clover's
   * PCI I/O driver merely to expose this independent GOP implementation.
   */
  Status = gBS->OpenProtocol(Controller, &gEfiPciIoProtocolGuid, (VOID **)&Pci,
                             This->DriverBindingHandle, Controller,
                             EFI_OPEN_PROTOCOL_GET_PROTOCOL);
  if (EFI_ERROR(Status)) { GOP_TRACE(L"GOP Start: OpenProtocol PCI I/O failed"); return Status; }
  GOP_TRACE(L"GOP Start: PCI I/O opened");

  GOP_TRACE(L"GOP Start: reading PCI command");
  Status = Pci->Pci.Read(Pci, EfiPciIoWidthUint16, 0x04, 1, &Command);
  GOP_TRACE(L"GOP Start: PCI command read returned");
  if (EFI_ERROR(Status) || (Command & 0x0002) == 0) {
    Status = EFI_NOT_READY;
    goto FailPciIo;
  }

  P = AllocateZeroPool(sizeof(*P));
  if (P == NULL) { Status = EFI_OUT_OF_RESOURCES; goto FailPciIo; }
  P->Signature = GOP_SIGNATURE;
  P->Controller = Controller;
  P->PciIo = Pci;
  GOP_TRACE(L"GOP Start: entering BuildModes");
  Status = BuildModes(P);
  GOP_TRACE(L"GOP Start: BuildModes returned");
  if (EFI_ERROR(Status)) goto FreePrivate;

  P->Gop.QueryMode = GopQueryMode;
  P->Gop.SetMode = GopSetMode;
  P->Gop.Blt = GopBlt;
  P->Gop.Mode = &P->GopMode;
  P->GopMode.MaxMode = (UINT32)P->ModeCount;
  P->GopMode.Mode = (UINT32)-1;
  GOP_TRACE(L"GOP Start: entering initial SetMode");
  Status = GopSetMode(&P->Gop, 0);
  GOP_TRACE(L"GOP Start: initial SetMode returned");
  if (EFI_ERROR(Status)) goto FreePrivate;

  GOP_TRACE(L"GOP Start: installing GOP protocol");
  Status = gBS->InstallProtocolInterface(&Controller, &gEfiGraphicsOutputProtocolGuid,
                                         EFI_NATIVE_INTERFACE, &P->Gop);
  if (EFI_ERROR(Status)) goto FreePrivate;

  GOP_TRACE(L"GOP Start: GOP installed successfully");
  /* Hold only a non-exclusive PCI I/O GET_PROTOCOL reference. */
  return EFI_SUCCESS;

FreePrivate:
  FreePool(P);
FailPciIo:
  gBS->CloseProtocol(Controller, &gEfiPciIoProtocolGuid,
                     This->DriverBindingHandle, Controller);
  return Status;
}

STATIC EFI_STATUS EFIAPI
DriverStop(EFI_DRIVER_BINDING_PROTOCOL *This, EFI_HANDLE Controller,
           UINTN NumberOfChildren, EFI_HANDLE *ChildHandleBuffer)
{
  EFI_STATUS Status;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  RX_GOP_PRIVATE *P;
  Status = gBS->OpenProtocol(Controller, &gEfiGraphicsOutputProtocolGuid,
                             (VOID **)&Gop, This->DriverBindingHandle, Controller,
                             EFI_OPEN_PROTOCOL_GET_PROTOCOL);
  if (EFI_ERROR(Status)) return Status;
  P = RX_PRIVATE_FROM_GOP(Gop);
  gBS->CloseProtocol(Controller, &gEfiGraphicsOutputProtocolGuid,
                     This->DriverBindingHandle, Controller);
  Status = gBS->UninstallProtocolInterface(Controller, &gEfiGraphicsOutputProtocolGuid, Gop);
  if (EFI_ERROR(Status)) return Status;
  FreePool(P);
  return gBS->CloseProtocol(Controller, &gEfiPciIoProtocolGuid,
                            This->DriverBindingHandle, Controller);
}

EFI_STATUS EFIAPI
AmdRx570GopEntryPoint(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
  EFI_STATUS Status;

  mBinding.Supported = DriverSupported;
  mBinding.Start = DriverStart;
  mBinding.Stop = DriverStop;
  mBinding.Version = 0x10;
  mBinding.ImageHandle = ImageHandle;
  mBinding.DriverBindingHandle = ImageHandle;

  Status = gBS->InstallProtocolInterface(&ImageHandle, &gEfiDriverBindingProtocolGuid,
                                         EFI_NATIVE_INTERFACE, &mBinding);
  if (EFI_ERROR(Status)) return Status;

  /*
   * Private marker lets the remap application select this exact driver
   * image for ConnectController(), rather than asking Clover to choose
   * among every registered graphics driver.
   */
  mRxGopDriverMarker.Signature = RX_GOP_DRIVER_MARKER_SIGNATURE;
  mRxGopDriverMarker.Binding = &mBinding;
  mRxGopDriverMarker.Log = NULL;
  Status = gBS->InstallProtocolInterface(&ImageHandle, &mRxGopDriverMarkerGuid,
                                         EFI_NATIVE_INTERFACE, &mRxGopDriverMarker);
  if (EFI_ERROR(Status)) {
    gBS->UninstallProtocolInterface(ImageHandle, &gEfiDriverBindingProtocolGuid,
                                    &mBinding);
  }
  return Status;
}
