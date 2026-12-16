// SPDX-License-Identifier: GPL-3.0-or-later
/** @file AMD RX 570 GOP framebuffer descriptor relocation. */
#include <Uefi.h>
#include <Protocol/PciIo.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/DevicePath.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseMemoryLib.h>
#include "AmdGop.h"
#include "Bar1Log.h"

#define AMD_GOP_VENDOR_ID       0x1002
#define AMD_GOP_DEVICE_ID       0x67DF
#define AMD_GOP_BUS             4
#define AMD_GOP_DEVICE          0
#define AMD_GOP_FUNCTION        0
#define AMD_OLD_BAR0_BASE       0x00000000E0000000ULL
#define AMD_NEW_BAR0_BASE       0x0000000300000000ULL
#define AMD_NEW_BAR0_SIZE       0x0000000100000000ULL
#define GOP_TEST_WIDTH          8
#define GOP_TEST_HEIGHT         8

STATIC
EFI_STATUS
OpenAmdGop(
  IN EFI_HANDLE ImageHandle,
  OUT EFI_HANDLE *GopHandle,
  OUT EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN Index;

  if (GopHandle == NULL || Gop == NULL) return EFI_INVALID_PARAMETER;
  *GopHandle = NULL;
  *Gop = NULL;
  Handles = NULL;
  Count = 0;

  Status = gBS->LocateHandleBuffer(ByProtocol,
                                  &gEfiGraphicsOutputProtocolGuid,
                                  NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) return Status;

  for (Index = 0; Index < Count; ++Index) {
    EFI_GRAPHICS_OUTPUT_PROTOCOL *Candidate;
    EFI_DEVICE_PATH_PROTOCOL *DevicePath;
    EFI_DEVICE_PATH_PROTOCOL *Remaining;
    EFI_HANDLE PciHandle;
    EFI_PCI_IO_PROTOCOL *PciIo;
    UINTN Segment, Bus, Device, Function;
    UINT32 Id;
    BOOLEAN Match;

    Candidate = NULL;
    DevicePath = NULL;
    PciIo = NULL;
    PciHandle = NULL;
    Match = FALSE;

    Status = gBS->OpenProtocol(Handles[Index],
                              &gEfiGraphicsOutputProtocolGuid,
                              (VOID **)&Candidate,
                              ImageHandle, NULL,
                              EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (EFI_ERROR(Status) || Candidate == NULL) continue;

    Status = gBS->OpenProtocol(Handles[Index],
                              &gEfiDevicePathProtocolGuid,
                              (VOID **)&DevicePath,
                              ImageHandle, NULL,
                              EFI_OPEN_PROTOCOL_GET_PROTOCOL);
    if (!EFI_ERROR(Status) && DevicePath != NULL) {
      Remaining = DevicePath;
      Status = gBS->LocateDevicePath(&gEfiPciIoProtocolGuid,
                                     &Remaining, &PciHandle);
      if (!EFI_ERROR(Status) && PciHandle != NULL) {
        Status = gBS->OpenProtocol(PciHandle,
                                   &gEfiPciIoProtocolGuid,
                                   (VOID **)&PciIo,
                                   ImageHandle, NULL,
                                   EFI_OPEN_PROTOCOL_GET_PROTOCOL);
        if (!EFI_ERROR(Status) && PciIo != NULL) {
          Status = PciIo->GetLocation(PciIo, &Segment, &Bus,
                                      &Device, &Function);
          if (!EFI_ERROR(Status) &&
              Segment == 0 && Bus == AMD_GOP_BUS &&
              Device == AMD_GOP_DEVICE &&
              Function == AMD_GOP_FUNCTION) {
            Status = PciIo->Pci.Read(PciIo, EfiPciIoWidthUint32,
                                     0, 1, &Id);
            if (!EFI_ERROR(Status) &&
                (UINT16)Id == AMD_GOP_VENDOR_ID &&
                (UINT16)(Id >> 16) == AMD_GOP_DEVICE_ID) {
              Match = TRUE;
            }
          }
        }
        if (PciIo != NULL) {
          gBS->CloseProtocol(PciHandle, &gEfiPciIoProtocolGuid,
                             ImageHandle, NULL);
        }
      }
      gBS->CloseProtocol(Handles[Index],
                         &gEfiDevicePathProtocolGuid,
                         ImageHandle, NULL);
    }

    if (Match) {
      *GopHandle = Handles[Index];
      *Gop = Candidate;
      FreePool(Handles);
      return EFI_SUCCESS;
    }

    gBS->CloseProtocol(Handles[Index],
                       &gEfiGraphicsOutputProtocolGuid,
                       ImageHandle, NULL);
  }

  FreePool(Handles);
  return EFI_NOT_FOUND;
}

STATIC
VOID
CloseAmdGop(IN EFI_HANDLE ImageHandle, IN EFI_HANDLE Handle)
{
  if (Handle != NULL) {
    gBS->CloseProtocol(Handle, &gEfiGraphicsOutputProtocolGuid,
                       ImageHandle, NULL);
  }
}

EFI_STATUS
EFIAPI
CaptureAmdGop(IN EFI_HANDLE ImageHandle, OUT AMD_GOP_SNAPSHOT *Snapshot)
{
  EFI_STATUS Status;
  EFI_HANDLE Handle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;

  if (Snapshot == NULL) return EFI_INVALID_PARAMETER;
  SetMem(Snapshot, sizeof(*Snapshot), 0);
  Handle = NULL;
  Gop = NULL;

  Status = OpenAmdGop(ImageHandle, &Handle, &Gop);
  Bar1LogStatus(L"AMD GOP: locate GPU-associated GOP", Status);
  if (EFI_ERROR(Status)) return Status;

  if (Gop->Mode == NULL || Gop->Mode->Info == NULL ||
      Gop->Mode->FrameBufferSize == 0 ||
      Gop->Mode->FrameBufferBase < AMD_OLD_BAR0_BASE ||
      Gop->Mode->FrameBufferBase >= AMD_OLD_BAR0_BASE + 0x10000000ULL ||
      Gop->Mode->FrameBufferSize >
        (AMD_OLD_BAR0_BASE + 0x10000000ULL) - Gop->Mode->FrameBufferBase) {
    Status = EFI_COMPROMISED_DATA;
  } else {
    Snapshot->Handle = Handle;
    Snapshot->FrameBufferBase = Gop->Mode->FrameBufferBase;
    Snapshot->FrameBufferSize = Gop->Mode->FrameBufferSize;
    Snapshot->ModeNumber = Gop->Mode->Mode;
    Snapshot->Valid = TRUE;
    Bar1LogPrint(L"AMD GOP snapshot: handle=%p mode=%u framebuffer=0x%016Lx size=0x%Lx offset=0x%Lx\n",
                 Handle, Snapshot->ModeNumber, Snapshot->FrameBufferBase,
                 (UINT64)Snapshot->FrameBufferSize,
                 Snapshot->FrameBufferBase - AMD_OLD_BAR0_BASE);
  }

  CloseAmdGop(ImageHandle, Handle);
  return Status;
}

STATIC
EFI_STATUS
TestAmdGopBlt(IN EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop)
{
  EFI_STATUS ReadStatus, WriteStatus;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *Pixels;
  UINTN Bytes;

  Bytes = GOP_TEST_WIDTH * GOP_TEST_HEIGHT *
          sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL);
  Pixels = AllocatePool(Bytes);
  if (Pixels == NULL) return EFI_OUT_OF_RESOURCES;

  ReadStatus = Gop->Blt(Gop, Pixels, EfiBltVideoToBltBuffer,
                        0, 0, 0, 0, GOP_TEST_WIDTH, GOP_TEST_HEIGHT,
                        GOP_TEST_WIDTH * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
  Bar1LogStatus(L"AMD GOP BLT video-to-buffer", ReadStatus);

  WriteStatus = EFI_NOT_STARTED;
  if (!EFI_ERROR(ReadStatus)) {
    WriteStatus = Gop->Blt(Gop, Pixels, EfiBltBufferToVideo,
                            0, 0, 0, 0, GOP_TEST_WIDTH, GOP_TEST_HEIGHT,
                            GOP_TEST_WIDTH * sizeof(EFI_GRAPHICS_OUTPUT_BLT_PIXEL));
    Bar1LogStatus(L"AMD GOP BLT buffer-to-video", WriteStatus);
  }
  FreePool(Pixels);
  return EFI_ERROR(ReadStatus) ? ReadStatus : WriteStatus;
}

EFI_STATUS
EFIAPI
RelocateAmdGopFramebuffer(
  IN EFI_HANDLE ImageHandle,
  IN CONST AMD_GOP_SNAPSHOT *Snapshot
  )
{
  EFI_STATUS Status;
  EFI_HANDLE Handle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  UINT64 Offset;
  UINT64 NewBase;

  if (Snapshot == NULL || !Snapshot->Valid) return EFI_INVALID_PARAMETER;
  Handle = NULL;
  Gop = NULL;

  Status = OpenAmdGop(ImageHandle, &Handle, &Gop);
  if (EFI_ERROR(Status)) return Status;
  if (Handle != Snapshot->Handle || Gop->Mode == NULL ||
      Gop->Mode->FrameBufferBase != Snapshot->FrameBufferBase ||
      Gop->Mode->FrameBufferSize != Snapshot->FrameBufferSize) {
    Status = EFI_ABORTED;
    goto Done;
  }

  Offset = Snapshot->FrameBufferBase - AMD_OLD_BAR0_BASE;
  if (Offset > AMD_NEW_BAR0_SIZE ||
      (UINT64)Snapshot->FrameBufferSize > AMD_NEW_BAR0_SIZE - Offset) {
    Status = EFI_BAD_BUFFER_SIZE;
    goto Done;
  }

  NewBase = AMD_NEW_BAR0_BASE + Offset;
  Bar1LogPrint(L"AMD GOP relocate: old=0x%016Lx offset=0x%Lx new=0x%016Lx size=0x%Lx\n",
               Snapshot->FrameBufferBase, Offset, NewBase,
               (UINT64)Snapshot->FrameBufferSize);

  // GOP publishes the framebuffer's physical base in Mode. Relocate that
  // descriptor by preserving its exact offset within BAR0; do not change the
  // mode, resolution, stride, pixel format, or framebuffer size.
  Gop->Mode->FrameBufferBase = NewBase;
  if (Gop->Mode->FrameBufferBase != NewBase ||
      Gop->Mode->FrameBufferBase - AMD_NEW_BAR0_BASE != Offset) {
    Status = EFI_DEVICE_ERROR;
    Gop->Mode->FrameBufferBase = Snapshot->FrameBufferBase;
    goto Done;
  }
  Bar1LogPrint(L"AMD GOP offset check: oldOffset=0x%Lx newOffset=0x%Lx PASS\n",
               Snapshot->FrameBufferBase - AMD_OLD_BAR0_BASE,
               Gop->Mode->FrameBufferBase - AMD_NEW_BAR0_BASE);

  Status = TestAmdGopBlt(Gop);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD GOP relocated BLT failed; restoring original descriptor.\n");
    Gop->Mode->FrameBufferBase = Snapshot->FrameBufferBase;
    goto Done;
  }

  Bar1LogPrint(L"AMD GOP descriptor relocated and BLT round-trip passed.\n");

Done:
  CloseAmdGop(ImageHandle, Handle);
  return Status;
}

VOID
EFIAPI
RestoreAmdGopFramebuffer(
  IN EFI_HANDLE ImageHandle,
  IN CONST AMD_GOP_SNAPSHOT *Snapshot
  )
{
  EFI_HANDLE Handle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  EFI_STATUS Status;

  if (Snapshot == NULL || !Snapshot->Valid) return;
  Handle = NULL;
  Gop = NULL;
  Status = OpenAmdGop(ImageHandle, &Handle, &Gop);
  Bar1LogStatus(L"AMD GOP rollback: reopen GOP", Status);
  if (!EFI_ERROR(Status) && Handle == Snapshot->Handle &&
      Gop->Mode != NULL) {
    Gop->Mode->FrameBufferBase = Snapshot->FrameBufferBase;
    Bar1LogEvent(L"AMD GOP rollback: original framebuffer descriptor restored");
  } else if (!EFI_ERROR(Status)) {
    Bar1LogEvent(L"AMD GOP rollback: handle/mode changed; descriptor not modified");
  }
  if (Handle != NULL) CloseAmdGop(ImageHandle, Handle);
}
