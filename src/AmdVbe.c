// SPDX-License-Identifier: GPL-3.0-or-later
/** @file
  Read-only legacy INT 10h / VBE probe for the relocated RX 570.

  Uses EDK II BaseLib's x64 16-bit thunk. This is the first isolated piece of
  the project-owned GOP path: it determines whether the card's legacy video
  BIOS still exposes usable VBE linear-framebuffer modes after BAR relocation.
  It deliberately does not call VBE 4F02 (Set Mode) and does not publish GOP.
**/
#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include "Bar1Log.h"
#include "AmdVbe.h"

#define AMD_VBE_INT10                 0x10
#define AMD_VBE_CONTROLLER_INFO       0x4F00
#define AMD_VBE_FUNCTION_MODE_INFO            0x4F01
#define AMD_VBE_SUCCESS               0x004F
#define AMD_VBE_MODE_SUPPORTED        0x0001
#define AMD_VBE_MODE_GRAPHICS         0x0010
#define AMD_VBE_MODE_LINEAR_FB        0x0080
#define AMD_VBE_MODE_LFB_REQUEST      0x4000
#define AMD_VBE_DIRECT_COLOR          0x06
#define AMD_VBE_MODE_LIST_LIMIT       128
#define AMD_VBE_LOW_MEMORY_MAX        0x000FFFFFULL
#define AMD_VBE_INFO_BLOCK_SIZE       512

#pragma pack(1)
typedef struct {
  CHAR8  Signature[4];
  UINT16 Version;
  UINT32 OemStringPtr;
  UINT32 Capabilities;
  UINT32 VideoModePtr;
  UINT16 TotalMemory;
} AMD_VBE_INFO;

typedef struct {
  UINT16 ModeAttributes;
  UINT8  WinAAttributes;
  UINT8  WinBAttributes;
  UINT16 WinGranularity;
  UINT16 WinSize;
  UINT16 WinASegment;
  UINT16 WinBSegment;
  UINT32 WindowFunction;
  UINT16 BytesPerScanLine;
  UINT16 XResolution;
  UINT16 YResolution;
  UINT8  XCharSize;
  UINT8  YCharSize;
  UINT8  NumberOfPlanes;
  UINT8  BitsPerPixel;
  UINT8  NumberOfBanks;
  UINT8  MemoryModel;
  UINT8  BankSize;
  UINT8  NumberOfImagePages;
  UINT8  Reserved1;
  UINT8  RedMaskSize;
  UINT8  RedFieldPosition;
  UINT8  GreenMaskSize;
  UINT8  GreenFieldPosition;
  UINT8  BlueMaskSize;
  UINT8  BlueFieldPosition;
  UINT8  ReservedMaskSize;
  UINT8  ReservedFieldPosition;
  UINT8  DirectColorModeInfo;
  UINT32 PhysBasePtr;
  UINT32 OffScreenMemOffset;
  UINT16 OffScreenMemSize;
  UINT16 LinBytesPerScanLine;
  UINT8  BnkNumberOfImagePages;
  UINT8  LinNumberOfImagePages;
  UINT8  LinRedMaskSize;
  UINT8  LinRedFieldPosition;
  UINT8  LinGreenMaskSize;
  UINT8  LinGreenFieldPosition;
  UINT8  LinBlueMaskSize;
  UINT8  LinBlueFieldPosition;
  UINT8  LinReservedMaskSize;
  UINT8  LinReservedFieldPosition;
  UINT32 MaxPixelClock;
  UINT8  Pad[190];
} AMD_VBE_MODE_INFO_BLOCK;
#pragma pack()

typedef struct {
  THUNK_CONTEXT Context;
  EFI_PHYSICAL_ADDRESS BufferBase;
  UINT32 BufferSize;
} AMD_VBE_THUNK;

STATIC EFI_STATUS
AllocateLowPages(
  IN UINTN Pages,
  OUT EFI_PHYSICAL_ADDRESS *Address
  )
{
  EFI_PHYSICAL_ADDRESS MaximumAddress;

  if (Address == NULL || Pages == 0) return EFI_INVALID_PARAMETER;
  MaximumAddress = AMD_VBE_LOW_MEMORY_MAX;
  {
    EFI_STATUS Status;
    Status = gBS->AllocatePages(AllocateMaxAddress, EfiACPIMemoryNVS,
                                Pages, &MaximumAddress);
    if (!EFI_ERROR(Status)) *Address = MaximumAddress;
    return Status;
  }
}

STATIC VOID
FreeLowPages(IN EFI_PHYSICAL_ADDRESS Address, IN UINTN Pages)
{
  if (Address != 0 && Pages != 0) {
    gBS->FreePages(Address, Pages);
  }
}

/*
 * Invoke the existing INT 10h vector using EDK II's x64 real-mode thunk.
 * The thunk buffer and its temporary stack both remain below 1 MiB.
 */
STATIC EFI_STATUS
AmdVbeInt10(
  IN OUT AMD_VBE_THUNK *Thunk,
  IN EFI_PHYSICAL_ADDRESS StubAddress,
  IN OUT IA32_REGISTER_SET *Registers
  )
{
  EFI_STATUS Status;
  IA32_REGISTER_SET State;
  UINTN StackAddress;
  UINTN SavedFlags;

  if (Thunk == NULL || Registers == NULL || Thunk->Context.RealModeBuffer == NULL ||
      StubAddress == 0 || StubAddress >= 0x100000) {
    return EFI_INVALID_PARAMETER;
  }

  SetMem(&State, sizeof(State), 0);
  State.E.EDI = Registers->E.EDI;
  State.E.ESI = Registers->E.ESI;
  State.E.EBP = Registers->E.EBP;
  State.E.EBX = Registers->E.EBX;
  State.E.EDX = Registers->E.EDX;
  State.E.ECX = Registers->E.ECX;
  State.E.EAX = Registers->E.EAX;
  State.E.DS = Registers->E.DS;
  State.E.ES = Registers->E.ES;
  State.E.FS = Registers->E.FS;
  State.E.GS = Registers->E.GS;

  // Reserved bit 1, IF=0, IOPL=3. Keep hardware IRQs masked during the
  // probe because this application does not switch the legacy 8259 mode.
  State.E.EFLAGS.UintN = 0x3002;
  // AsmThunk16 enters through a FAR CALL and requires RETF. The tiny
  // low-memory stub executes INT 10h (which supplies the BIOS interrupt
  // frame) and then RETF back to the thunk. Calling the IVT handler directly
  // is invalid because the handler expects an interrupt frame and IRETs.
  State.E.CS = (UINT16)(StubAddress >> 4);
  State.E.Eip = (UINT16)(StubAddress & 0x0F);

  StackAddress = (UINTN)Thunk->Context.RealModeBuffer +
                 Thunk->Context.RealModeBufferSize - sizeof(UINT16);
  State.E.SS = (UINT16)(((StackAddress >> 16) << 12) & 0xFFFF);
  State.E.ESP = (UINT16)(StackAddress & 0xFFFF);

  Thunk->Context.RealModeState = &State;
  SavedFlags = AsmReadEflags();
  DisableInterrupts();
  AsmThunk16(&Thunk->Context);
  if ((SavedFlags & 0x200) != 0) EnableInterrupts();

  CopyMem(Registers, &State, sizeof(State));
  Status = (State.E.EFLAGS.Bits.CF != 0) ? EFI_DEVICE_ERROR : EFI_SUCCESS;
  return Status;
}

STATIC EFI_STATUS
CallVbe(
  IN OUT AMD_VBE_THUNK *Thunk,
  IN UINT16 Function,
  IN UINT16 Cx,
  IN EFI_PHYSICAL_ADDRESS DataAddress,
  IN EFI_PHYSICAL_ADDRESS StubAddress,
  OUT IA32_REGISTER_SET *Registers
  )
{
  EFI_STATUS Status;

  SetMem(Registers, sizeof(*Registers), 0);
  Registers->E.EAX = Function;
  Registers->E.ECX = Cx;
  Registers->E.ES = (UINT16)(DataAddress >> 4);
  Registers->E.EDI = (UINT32)(DataAddress & 0x0F);

  Status = AmdVbeInt10(Thunk, StubAddress, Registers);
  if (EFI_ERROR(Status)) return Status;
  if ((Registers->E.EAX & 0xFFFF) != AMD_VBE_SUCCESS) {
    Bar1LogPrint(L"AMD VBE: function 0x%04x returned AX=0x%04x\n",
                 Function, (UINT16)Registers->E.EAX);
    return EFI_UNSUPPORTED;
  }
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI
ProbeAmdVbeModes(
  IN EFI_PHYSICAL_ADDRESS OriginalBar0Base,
  IN UINT64 OriginalBar0Size,
  IN EFI_PHYSICAL_ADDRESS RelocatedBar0Base,
  IN UINT64 RelocatedBar0Size
  )
{
  EFI_STATUS Status;
  AMD_VBE_THUNK Thunk;
  EFI_PHYSICAL_ADDRESS InfoAddress;
  EFI_PHYSICAL_ADDRESS ModeAddress;
  EFI_PHYSICAL_ADDRESS StubAddress;
  UINTN InfoPages;
  UINTN ModePages;
  UINTN StubPages;
  UINT8 *Int10Stub;
  UINT32 RealModeBufferSize;
  UINT32 ExtraStackSize;
  UINTN ThunkPages;
  EFI_PHYSICAL_ADDRESS ThunkAddress;
  AMD_VBE_INFO *Info;
  AMD_VBE_MODE_INFO_BLOCK *ModeInfo;
  IA32_REGISTER_SET Registers;
  UINT64 ModeListAddress;
  UINT16 ModeNumber;
  UINTN Index;
  UINTN ModesSeen;
  UINTN LfbModes;
  UINT64 FrameBufferBase;
  UINT64 FrameBufferSize;
  UINT64 Pitch;
  UINT64 OriginalBar0End;
  UINT64 RelocatedBar0End;
  BOOLEAN InOriginalAperture;
  BOOLEAN InRelocatedAperture;
  BOOLEAN ValidGeometry;
  BOOLEAN FoundUsable;

  SetMem(&Thunk, sizeof(Thunk), 0);
  InfoAddress = 0;
  ModeAddress = 0;
  StubAddress = 0;
  ThunkAddress = 0;
  StubPages = 1;
  InfoPages = EFI_SIZE_TO_PAGES(AMD_VBE_INFO_BLOCK_SIZE);
  ModePages = EFI_SIZE_TO_PAGES(sizeof(AMD_VBE_MODE_INFO_BLOCK) + 16);
  ModesSeen = 0;
  LfbModes = 0;
  FoundUsable = FALSE;

  if (OriginalBar0Size == 0 || RelocatedBar0Size == 0 ||
      OriginalBar0Base > MAX_UINT64 - OriginalBar0Size ||
      RelocatedBar0Base > MAX_UINT64 - RelocatedBar0Size) {
    return EFI_INVALID_PARAMETER;
  }
  OriginalBar0End = OriginalBar0Base + OriginalBar0Size;
  RelocatedBar0End = RelocatedBar0Base + RelocatedBar0Size;

  Bar1LogEvent(L"AMD VBE: starting read-only INT 10h / VBE mode discovery");

  AsmGetThunk16Properties(&RealModeBufferSize, &ExtraStackSize);
  if (RealModeBufferSize == 0 || ExtraStackSize > MAX_UINT32 - 64 ||
      RealModeBufferSize > MAX_UINT32 - ExtraStackSize - 64) {
    return EFI_UNSUPPORTED;
  }
  ThunkPages = EFI_SIZE_TO_PAGES((UINTN)RealModeBufferSize +
                                 (UINTN)ExtraStackSize + 64);
  Status = AllocateLowPages(ThunkPages, &ThunkAddress);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD VBE: could not allocate low-memory thunk buffer: %r\n", Status);
    goto Done;
  }

  Thunk.BufferBase = ThunkAddress;
  Thunk.BufferSize = (UINT32)(ThunkPages * EFI_PAGE_SIZE);
  Thunk.Context.RealModeBuffer = (VOID *)(UINTN)ThunkAddress;
  Thunk.Context.RealModeBufferSize = Thunk.BufferSize;
  Thunk.Context.ThunkAttributes =
    THUNK_ATTRIBUTE_BIG_REAL_MODE | THUNK_ATTRIBUTE_DISABLE_A20_MASK_INT_15;
  AsmPrepareThunk16(&Thunk.Context);

  Status = AllocateLowPages(StubPages, &StubAddress);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD VBE: could not allocate low-memory INT 10h stub: %r\\n", Status);
    goto Done;
  }
  Int10Stub = (UINT8 *)(UINTN)StubAddress;
  SetMem(Int10Stub, EFI_PAGE_SIZE, 0x90);
  Int10Stub[0] = 0xCD; // INT 10h
  Int10Stub[1] = AMD_VBE_INT10;
  Int10Stub[2] = 0xCB; // RETF to AsmThunk16

  Status = AllocateLowPages(InfoPages, &InfoAddress);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD VBE: could not allocate VBE controller block: %r\n", Status);
    goto Done;
  }
  Status = AllocateLowPages(ModePages, &ModeAddress);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD VBE: could not allocate VBE mode block: %r\n", Status);
    goto Done;
  }

  Info = (AMD_VBE_INFO *)(UINTN)InfoAddress;
  ModeInfo = (AMD_VBE_MODE_INFO_BLOCK *)(UINTN)ModeAddress;
  SetMem(Info, AMD_VBE_INFO_BLOCK_SIZE, 0);
  CopyMem(Info->Signature, "VBE2", 4);

  Status = CallVbe(&Thunk, AMD_VBE_CONTROLLER_INFO, 0, InfoAddress,
                   StubAddress, &Registers);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD VBE: controller query failed: %r AX=0x%04x\n",
                 Status, (UINT16)Registers.E.EAX);
    goto Done;
  }
  if (CompareMem(Info->Signature, "VESA", 4) != 0 ||
      Info->Version < 0x0200 || Info->VideoModePtr == 0) {
    Bar1LogPrint(L"AMD VBE: invalid controller block signature=%02x%02x%02x%02x version=0x%04x list=0x%08x\n",
                 (UINT8)Info->Signature[0], (UINT8)Info->Signature[1],
                 (UINT8)Info->Signature[2], (UINT8)Info->Signature[3],
                 Info->Version, Info->VideoModePtr);
    Status = EFI_COMPROMISED_DATA;
    goto Done;
  }

  ModeListAddress = ((UINT64)(Info->VideoModePtr >> 16) << 4) +
                    (UINT64)(Info->VideoModePtr & 0xFFFF);
  if (ModeListAddress >= 0x100000 ||
      ModeListAddress + AMD_VBE_MODE_LIST_LIMIT * sizeof(UINT16) > 0x100000) {
    Bar1LogPrint(L"AMD VBE: mode-list pointer is outside readable conventional memory: 0x%Lx\n",
                 ModeListAddress);
    Status = EFI_COMPROMISED_DATA;
    goto Done;
  }

  Bar1LogPrint(L"AMD VBE: version=%u.%02u total-memory=%u KiB mode-list=0x%05Lx\n",
               Info->Version >> 8, Info->Version & 0xFF,
               Info->TotalMemory * 64, ModeListAddress);

  for (Index = 0; Index < AMD_VBE_MODE_LIST_LIMIT; ++Index) {
    ModeNumber = ((volatile UINT16 *)(UINTN)ModeListAddress)[Index];
    if (ModeNumber == 0xFFFF) break;
    ++ModesSeen;

    SetMem(ModeInfo, sizeof(*ModeInfo), 0);
    Status = CallVbe(&Thunk, AMD_VBE_FUNCTION_MODE_INFO, ModeNumber,
                     ModeAddress, StubAddress, &Registers);
    if (EFI_ERROR(Status)) {
      Bar1LogPrint(L"AMD VBE: mode 0x%04x info query failed: %r\\n",
                   ModeNumber, Status);
      continue;
    }

    if ((ModeInfo->ModeAttributes &
         (AMD_VBE_MODE_SUPPORTED | AMD_VBE_MODE_GRAPHICS | AMD_VBE_MODE_LINEAR_FB)) !=
        (AMD_VBE_MODE_SUPPORTED | AMD_VBE_MODE_GRAPHICS | AMD_VBE_MODE_LINEAR_FB) ||
        ModeInfo->MemoryModel != AMD_VBE_DIRECT_COLOR ||
        ModeInfo->BitsPerPixel < 24 ||
        ModeInfo->XResolution == 0 || ModeInfo->YResolution == 0 ||
        ModeInfo->PhysBasePtr == 0) {
      continue;
    }

    ++LfbModes;
    Pitch = (Info->Version >= 0x0300 && ModeInfo->LinBytesPerScanLine != 0)
              ? ModeInfo->LinBytesPerScanLine : ModeInfo->BytesPerScanLine;
    ValidGeometry = (Pitch >=
                     (((UINT64)ModeInfo->XResolution * ModeInfo->BitsPerPixel + 7) / 8)) &&
                    (ModeInfo->YResolution <= MAX_UINT64 / Pitch);
    FrameBufferSize = ValidGeometry ? Pitch * ModeInfo->YResolution : 0;
    FrameBufferBase = ModeInfo->PhysBasePtr;

    InOriginalAperture = (FrameBufferBase >= OriginalBar0Base &&
                          FrameBufferBase < OriginalBar0End);
    if (InOriginalAperture) {
      FrameBufferBase = RelocatedBar0Base +
                        (FrameBufferBase - OriginalBar0Base);
    }
    InRelocatedAperture = (FrameBufferBase >= RelocatedBar0Base &&
                           FrameBufferBase < RelocatedBar0End &&
                           FrameBufferSize != 0 &&
                           FrameBufferSize <= RelocatedBar0End - FrameBufferBase);

    Bar1LogPrint(
      L"AMD VBE LFB mode=0x%03x %ux%u bpp=%u pitch=%Lu phys=0x%08x translated=0x%016Lx bytes=0x%Lx old-range=%s new-range=%s\n",
      ModeNumber, ModeInfo->XResolution, ModeInfo->YResolution,
      ModeInfo->BitsPerPixel, Pitch, ModeInfo->PhysBasePtr,
      FrameBufferBase, FrameBufferSize,
      InOriginalAperture ? L"yes" : L"no",
      InRelocatedAperture ? L"yes" : L"no");

    if (ValidGeometry && InRelocatedAperture) FoundUsable = TRUE;
  }

  Bar1LogPrint(L"AMD VBE: discovered %u modes, %u linear direct-color candidates; relocated-aperture candidate=%s. No video mode was changed.\n",
               ModesSeen, LfbModes, FoundUsable ? L"yes" : L"no");
  Status = FoundUsable ? EFI_SUCCESS : EFI_NOT_FOUND;

Done:
  if (ModeAddress != 0) FreeLowPages(ModeAddress, ModePages);
  if (StubAddress != 0) FreeLowPages(StubAddress, StubPages);
  if (InfoAddress != 0) FreeLowPages(InfoAddress, InfoPages);
  if (ThunkAddress != 0) FreeLowPages(ThunkAddress, ThunkPages);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD VBE probe finished without a usable LFB candidate: %r\n", Status);
  }
  return Status;
}
