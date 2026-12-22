// SPDX-License-Identifier: GPL-3.0-or-later
/**
  RX 570 GOP framebuffer relocation.

  This deliberately does not disconnect/reconnect the video driver and does
  not call SetMode(). It preserves the GOP framebuffer's byte offset within
  BAR0 while BAR0 is moved to its new 64-bit aperture.
**/
#include <Uefi.h>
#include <Protocol/PciIo.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/DevicePath.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseMemoryLib.h>
#include "AmdGop.h"
#include "Bar1Log.h"

#define AMD_GOP_VENDOR_ID  0x1002
#define AMD_GOP_DEVICE_ID  0x67DF

#define AMD_GOP_TEST_WIDTH  8
#define AMD_GOP_TEST_HEIGHT 8

STATIC EFI_STATUS
TestAmdGopBltRoundTrip(IN EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop)
{
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *Pixels;
  UINTN BufferBytes;
  EFI_STATUS ReadStatus, WriteStatus, Result;

  if (Gop == NULL || Gop->Blt == NULL || Gop->Mode == NULL ||
      Gop->Mode->Info == NULL ||
      Gop->Mode->Info->HorizontalResolution < AMD_GOP_TEST_WIDTH ||
      Gop->Mode->Info->VerticalResolution < AMD_GOP_TEST_HEIGHT)
    return EFI_UNSUPPORTED;

  BufferBytes = AMD_GOP_TEST_WIDTH * AMD_GOP_TEST_HEIGHT *
                sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL);
  Pixels = AllocatePool(BufferBytes);
  if (Pixels == NULL) return EFI_OUT_OF_RESOURCES;

  ReadStatus = Gop->Blt(
                   Gop, Pixels, EfiBltVideoToBltBuffer,
                   0, 0, 0, 0,
                   AMD_GOP_TEST_WIDTH, AMD_GOP_TEST_HEIGHT,
                   AMD_GOP_TEST_WIDTH * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
  Bar1LogStatus(L"AMD GOP BLT VideoToBltBuffer", ReadStatus);

  WriteStatus = EFI_NOT_STARTED;
  if (!EFI_ERROR(ReadStatus)) {
    /*
     * Write back the exact pixels just read. This exercises both GOP BLT
     * directions without intentionally changing the visible image.
     */
    WriteStatus = Gop->Blt(
                      Gop, Pixels, EfiBltBufferToVideo,
                      0, 0, 0, 0,
                      AMD_GOP_TEST_WIDTH, AMD_GOP_TEST_HEIGHT,
                      AMD_GOP_TEST_WIDTH * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
    Bar1LogStatus(L"AMD GOP BLT BltBufferToVideo (same pixels)", WriteStatus);
  }

  Result = EFI_ERROR(ReadStatus) ? ReadStatus : WriteStatus;
  FreePool(Pixels);
  return Result;
}

STATIC BOOLEAN
RangeFits(
  IN UINT64 Base,
  IN UINT64 Length,
  IN UINT64 ApertureBase,
  IN UINT64 ApertureSize
  )
{
  UINT64 Offset;

  if (Length == 0 || ApertureSize == 0 ||
      ApertureBase > MAX_UINT64 - ApertureSize ||
      Base < ApertureBase) {
    return FALSE;
  }

  Offset = Base - ApertureBase;
  return (Offset <= ApertureSize &&
          Length <= ApertureSize - Offset);
}

/*
 * Find the GOP whose device path resolves to this exact PCI I/O controller,
 * and confirm the controller is the expected AMD RX 570.
 *
 * On success the GOP protocol is intentionally left open. The context owns
 * that open until ReleaseAmdGopFramebufferContext().
 */
STATIC EFI_STATUS
OpenAmdGop(
  IN EFI_HANDLE Agent,
  IN EFI_HANDLE Controller,
  OUT EFI_HANDLE *GopHandle,
  OUT EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count, Index;

  if (Agent == NULL || Controller == NULL || GopHandle == NULL || Gop == NULL)
    return EFI_INVALID_PARAMETER;

  *GopHandle = NULL;
  *Gop = NULL;
  Handles = NULL;
  Count = 0;
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiGraphicsOutputProtocolGuid,
                                  NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) return Status;

  for (Index = 0; Index < Count; ++Index) {
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Candidate;
    EFI_DEVICE_PATH_PROTOCOL *Path, *Remaining;
    EFI_HANDLE PciHandle;
    EFI_PCI_IO_PROTOCOL *PciIo;
    UINT32 Id;
    BOOLEAN Match;

    Candidate = NULL;
    Path = NULL;
    PciIo = NULL;
    PciHandle = NULL;
    Match = FALSE;

    Status = gBS->OpenProtocol(Handles[Index], &gEfiGraphicsOutputProtocolGuid,
                              (VOID **)&Candidate, Agent, NULL,
                              EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (EFI_ERROR(Status) || Candidate == NULL) continue;

    Status = gBS->OpenProtocol(Handles[Index], &gEfiDevicePathProtocolGuid,
                              (VOID **)&Path, Agent, NULL,
                              EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (!EFI_ERROR(Status) && Path != NULL) {
      Remaining = Path;
      Status = gBS->LocateDevicePath(&gEfiPciIoProtocolGuid, &Remaining, &PciHandle);
      if (!EFI_ERROR(Status) && PciHandle == Controller) {
        Status = gBS->OpenProtocol(PciHandle, &gEfiPciIoProtocolGuid,
                                   (VOID **)&PciIo, Agent, NULL,
                                   EFI_OPEN_PROTOCOL_GET_PROTOCOL);
        if (!EFI_ERROR(Status) && PciIo != NULL) {
          Status = PciIo->Pci.Read(PciIo, EfiPciIoWidthUint32, 0, 1, &Id);
          if (!EFI_ERROR(Status) &&
              (UINT16)Id == AMD_GOP_VENDOR_ID &&
              (UINT16)(Id >> 16) == AMD_GOP_DEVICE_ID) {
            Match = TRUE;
          }
          gBS->CloseProtocol(PciHandle, &gEfiPciIoProtocolGuid, Agent, NULL);
        }
      }
      gBS->CloseProtocol(Handles[Index], &gEfiDevicePathProtocolGuid, Agent, NULL);
    }

    if (Match) {
      *GopHandle = Handles[Index];
      *Gop = Candidate;
      FreePool(Handles);
      return EFI_SUCCESS;
    }

    gBS->CloseProtocol(Handles[Index], &gEfiGraphicsOutputProtocolGuid, Agent, NULL);
  }

  FreePool(Handles);
  return EFI_NOT_FOUND;
}

EFI_STATUS EFIAPI
CaptureAmdGopFramebuffer(
  IN EFI_HANDLE AgentHandle,
  IN EFI_HANDLE Controller,
  IN EFI_PHYSICAL_ADDRESS OldBar0Base,
  IN UINT64 OldBar0Size,
  OUT AMD_GOP_FRAMEBUFFER_CONTEXT *Context
  )
{
  EFI_STATUS Status;
  EFI_HANDLE GopHandle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  EFI_PHYSICAL_ADDRESS FrameBufferBase;
  UINTN FrameBufferSize;

  if (Context == NULL || OldBar0Size == 0 ||
      OldBar0Base > MAX_UINT64 - OldBar0Size) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem(Context, sizeof(*Context));
  GopHandle = NULL;
  Gop = NULL;
  Status = OpenAmdGop(AgentHandle, Controller, &GopHandle, &Gop);
  if (EFI_ERROR(Status)) return Status;

  if (Gop->Mode == NULL || Gop->Mode->Info == NULL ||
      Gop->Mode->FrameBufferSize == 0) {
    gBS->CloseProtocol(GopHandle, &gEfiGraphicsOutputProtocolGuid,
                       AgentHandle, NULL);
    return EFI_COMPROMISED_DATA;
  }

  FrameBufferBase = Gop->Mode->FrameBufferBase;
  FrameBufferSize = Gop->Mode->FrameBufferSize;
  if (!RangeFits(FrameBufferBase, (UINT64)FrameBufferSize,
                 OldBar0Base, OldBar0Size)) {
    Bar1LogPrint(L"AMD GOP RELOCATION: refusing capture; framebuffer 0x%016Lx size 0x%Lx is not wholly inside old BAR0 0x%016Lx size 0x%Lx.\n",
                 FrameBufferBase, (UINT64)FrameBufferSize,
                 OldBar0Base, OldBar0Size);
    gBS->CloseProtocol(GopHandle, &gEfiGraphicsOutputProtocolGuid,
                       AgentHandle, NULL);
    return EFI_UNSUPPORTED;
  }

  Status = TestAmdGopBltRoundTrip(Gop);
  Bar1LogStatus(L"AMD GOP pre-relocation 8x8 BLT round-trip", Status);
  if (EFI_ERROR(Status)) {
    gBS->CloseProtocol(GopHandle, &gEfiGraphicsOutputProtocolGuid,
                       AgentHandle, NULL);
    return Status;
  }

  Context->AgentHandle = AgentHandle;
  Context->GopHandle = GopHandle;
  Context->Gop = Gop;
  Context->OldBar0Base = OldBar0Base;
  Context->OldBar0Size = OldBar0Size;
  Context->OriginalFrameBufferBase = FrameBufferBase;
  Context->FrameBufferSize = FrameBufferSize;
  Context->Captured = TRUE;

  Bar1LogPrint(L"AMD GOP CAPTURE: GOP=%p mode=%u %ux%u old-BAR0=0x%016Lx size=0x%Lx framebuffer=0x%016Lx size=0x%Lx offset=0x%Lx\n",
               GopHandle, Gop->Mode->Mode,
               Gop->Mode->Info->HorizontalResolution,
               Gop->Mode->Info->VerticalResolution,
               OldBar0Base, OldBar0Size,
               FrameBufferBase, (UINT64)FrameBufferSize,
               FrameBufferBase - OldBar0Base);
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI
RelocateAmdGopFramebuffer(
  IN AMD_GOP_FRAMEBUFFER_CONTEXT *Context,
  IN EFI_PHYSICAL_ADDRESS NewBar0Base,
  IN UINT64 NewBar0Size
  )
{
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  EFI_PHYSICAL_ADDRESS Offset, NewFrameBufferBase;
  EFI_STATUS Status;

  if (Context == NULL || !Context->Captured || Context->Gop == NULL ||
      NewBar0Size == 0 || NewBar0Base > MAX_UINT64 - NewBar0Size) {
    return EFI_INVALID_PARAMETER;
  }

  Gop = Context->Gop;
  if (Gop->Mode == NULL || Gop->Mode->Info == NULL ||
      Gop->Mode->FrameBufferBase != Context->OriginalFrameBufferBase ||
      Gop->Mode->FrameBufferSize != Context->FrameBufferSize) {
    return EFI_ABORTED;
  }

  Offset = Context->OriginalFrameBufferBase - Context->OldBar0Base;
  if (Offset > NewBar0Size ||
      (UINT64)Context->FrameBufferSize > NewBar0Size - Offset ||
      NewBar0Base > MAX_UINT64 - Offset) {
    return EFI_BAD_BUFFER_SIZE;
  }

  NewFrameBufferBase = NewBar0Base + Offset;
  if (!RangeFits(NewFrameBufferBase, (UINT64)Context->FrameBufferSize,
                 NewBar0Base, NewBar0Size)) {
    return EFI_BAD_BUFFER_SIZE;
  }

  Bar1LogPrint(L"AMD GOP RELOCATE: old framebuffer=0x%016Lx offset=0x%Lx new BAR0=0x%016Lx new framebuffer=0x%016Lx size=0x%Lx\n",
               Context->OriginalFrameBufferBase, Offset,
               NewBar0Base, NewFrameBufferBase,
               (UINT64)Context->FrameBufferSize);

  /*
   * Change only the published GOP mode descriptor. No SetMode(), driver
   * disconnect, or driver reconnect is performed.
   */
  Gop->Mode->FrameBufferBase = NewFrameBufferBase;
  if (Gop->Mode->FrameBufferBase != NewFrameBufferBase ||
      Gop->Mode->FrameBufferSize != Context->FrameBufferSize) {
    Gop->Mode->FrameBufferBase = Context->OriginalFrameBufferBase;
    return EFI_DEVICE_ERROR;
  }
  Context->Relocated = TRUE;

  /*
   * Exercise both directions through the existing GOP BLT implementation.
   * The test writes the exact pixels it just read back to the same rectangle.
   */
  Status = TestAmdGopBltRoundTrip(Gop);
  Bar1LogStatus(L"AMD GOP post-relocation 8x8 BLT round-trip", Status);
  if (EFI_ERROR(Status)) {
    Gop->Mode->FrameBufferBase = Context->OriginalFrameBufferBase;
    Context->Relocated = FALSE;
    return Status;
  }

  Bar1LogEvent(L"AMD GOP framebuffer descriptor relocated at the same BAR0 offset; GOP BLT round-trip passed");
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI
RestoreAmdGopFramebuffer(IN AMD_GOP_FRAMEBUFFER_CONTEXT *Context)
{
  if (Context == NULL || !Context->Captured || Context->Gop == NULL ||
      Context->Gop->Mode == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (Context->Relocated) {
    Context->Gop->Mode->FrameBufferBase = Context->OriginalFrameBufferBase;
    Context->Relocated = FALSE;
    if (Context->Gop->Mode->FrameBufferBase != Context->OriginalFrameBufferBase)
      return EFI_DEVICE_ERROR;
  }
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI
VerifyAmdGopFramebuffer(
  IN EFI_HANDLE AgentHandle,
  IN EFI_HANDLE Controller,
  IN EFI_PHYSICAL_ADDRESS ExpectedApertureBase,
  IN UINT64 ExpectedApertureSize
  )
{
  EFI_STATUS Status;
  EFI_HANDLE Handle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  EFI_PHYSICAL_ADDRESS FrameBufferBase;
  UINTN FrameBufferSize;
  UINT32 Width, Height;
  BOOLEAN InAperture;

  Handle = NULL;
  Gop = NULL;
  Status = OpenAmdGop(AgentHandle, Controller, &Handle, &Gop);
  if (EFI_ERROR(Status)) return Status;

  if (Gop->Mode == NULL || Gop->Mode->Info == NULL) {
    gBS->CloseProtocol(Handle, &gEfiGraphicsOutputProtocolGuid,
                       AgentHandle, NULL);
    return EFI_COMPROMISED_DATA;
  }

  FrameBufferBase = Gop->Mode->FrameBufferBase;
  FrameBufferSize = Gop->Mode->FrameBufferSize;
  Width = Gop->Mode->Info->HorizontalResolution;
  Height = Gop->Mode->Info->VerticalResolution;
  InAperture = RangeFits(FrameBufferBase, (UINT64)FrameBufferSize,
                         ExpectedApertureBase, ExpectedApertureSize);

  Bar1LogPrint(L"AMD GOP VERIFY: mode=%u %ux%u framebuffer=0x%016Lx size=0x%Lx target-BAR0=0x%016Lx size=0x%Lx %s\n",
               Gop->Mode->Mode, Width, Height,
               FrameBufferBase, (UINT64)FrameBufferSize,
               ExpectedApertureBase, ExpectedApertureSize,
               InAperture ? L"PASS" : L"FAIL");

  gBS->CloseProtocol(Handle, &gEfiGraphicsOutputProtocolGuid,
                     AgentHandle, NULL);
  return InAperture ? EFI_SUCCESS : EFI_DEVICE_ERROR;
}

VOID EFIAPI
ReleaseAmdGopFramebufferContext(IN AMD_GOP_FRAMEBUFFER_CONTEXT *Context)
{
  if (Context == NULL) return;
  if (Context->GopHandle != NULL && Context->AgentHandle != NULL) {
    gBS->CloseProtocol(Context->GopHandle, &gEfiGraphicsOutputProtocolGuid,
                       Context->AgentHandle, NULL);
  }
  ZeroMem(Context, sizeof(*Context));
}
