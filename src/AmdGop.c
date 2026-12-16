// SPDX-License-Identifier: GPL-3.0-or-later
/** @file AMD RX 570 GOP reinitialization after BAR relocation. */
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

/*
 * Relocate the GOP's published framebuffer base first, matching the active
 * NVIDIA path, then ask the GOP implementation to reapply the current mode.
 * Some GOP implementations may consume the updated mode descriptor during
 * SetMode; others may overwrite it from private state. The post-call checks
 * below distinguish those outcomes and force PCI rollback on a mismatch.
 */
STATIC
VOID
RefreshAmdConsole(VOID)
{
  EFI_STATUS Status;

  if (gST == NULL || gST->ConOut == NULL) {
    Bar1LogEvent(L"AMD GOP: console refresh skipped; ConOut unavailable");
    return;
  }

  Status = gST->ConOut->Reset(gST->ConOut, FALSE);
  Bar1LogStatus(L"AMD GOP console Reset after framebuffer relocation", Status);

  Status = gST->ConOut->ClearScreen(gST->ConOut);
  Bar1LogStatus(L"AMD GOP console ClearScreen after framebuffer relocation", Status);
}

STATIC
EFI_STATUS
ReinitializeAmdGop(
  IN EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop,
  IN UINT32 ModeNumber,
  IN UINT64 ExpectedBase,
  IN UINTN ExpectedSize
  )
{
  EFI_STATUS Status;

  if (Gop == NULL || Gop->Mode == NULL || Gop->Mode->Info == NULL ||
      Gop->SetMode == NULL) {
    return EFI_UNSUPPORTED;
  }

  if (Gop->Mode->Mode != ModeNumber ||
      Gop->Mode->FrameBufferSize != ExpectedSize) {
    return EFI_COMPROMISED_DATA;
  }

  Bar1LogPrint(
    L"AMD GOP: setting FrameBufferBase=0x%016Lx before SetMode(%u).\n",
    ExpectedBase,
    ModeNumber
    );

  Gop->Mode->FrameBufferBase = ExpectedBase;
  if (Gop->Mode->FrameBufferBase != ExpectedBase) {
    Bar1LogEvent(L"AMD GOP: framebuffer base assignment did not stick");
    return EFI_DEVICE_ERROR;
  }

  Bar1LogEvent(L"AMD GOP: framebuffer base updated; calling SetMode");
  Status = Gop->SetMode(Gop, ModeNumber);
  Bar1LogStatus(L"AMD GOP SetMode after framebuffer relocation", Status);
  if (EFI_ERROR(Status)) {
    return Status;
  }

  if (Gop->Mode == NULL || Gop->Mode->Info == NULL ||
      Gop->Mode->Mode != ModeNumber ||
      Gop->Mode->FrameBufferBase != ExpectedBase ||
      Gop->Mode->FrameBufferSize != ExpectedSize) {
    if (Gop->Mode != NULL) {
      Bar1LogPrint(
        L"AMD GOP post-SetMode mismatch: mode=%u base=0x%016Lx "
        L"size=0x%Lx expectedMode=%u expectedBase=0x%016Lx "
        L"expectedSize=0x%Lx\n",
        Gop->Mode->Mode,
        Gop->Mode->FrameBufferBase,
        (UINT64)Gop->Mode->FrameBufferSize,
        ModeNumber,
        ExpectedBase,
        (UINT64)ExpectedSize
        );
    }
    return EFI_DEVICE_ERROR;
  }

  Bar1LogEvent(L"AMD GOP: post-SetMode framebuffer descriptor verified");
  Status = TestAmdGopBlt(Gop);
  if (EFI_ERROR(Status)) return Status;

  // The UEFI shell may retain text-console state across the BAR move.
  // Reset and clear ConOut so its renderer is forced to touch the new GOP.
  RefreshAmdConsole();
  return EFI_SUCCESS;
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
  Bar1LogPrint(L"AMD GOP reinit: old=0x%016Lx offset=0x%Lx expectedNew=0x%016Lx size=0x%Lx\n",
               Snapshot->FrameBufferBase, Offset, NewBase,
               (UINT64)Snapshot->FrameBufferSize);

  Status = ReinitializeAmdGop(Gop, Snapshot->ModeNumber, NewBase,
                              Snapshot->FrameBufferSize);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD GOP driver did not establish a verified new framebuffer mapping; PCI transaction must roll back.\n");
    goto Done;
  }

  Bar1LogPrint(L"AMD GOP framebuffer descriptor, SetMode, BLT, and console refresh checks completed.\n");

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
  if (!EFI_ERROR(Status) && Handle == Snapshot->Handle) {
    Status = ReinitializeAmdGop(Gop, Snapshot->ModeNumber,
                                Snapshot->FrameBufferBase,
                                Snapshot->FrameBufferSize);
    Bar1LogStatus(L"AMD GOP rollback: restore original mode/mapping", Status);
  } else if (!EFI_ERROR(Status)) {
    Bar1LogEvent(L"AMD GOP rollback: handle changed; refusing to edit another GOP instance");
    Status = EFI_ABORTED;
  }
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"WARNING: GOP rollback/reinitialization failed: %r\n", Status);
  }
  if (Handle != NULL) CloseAmdGop(ImageHandle, Handle);
}
