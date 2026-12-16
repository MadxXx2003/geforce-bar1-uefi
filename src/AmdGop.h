// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef AMD_GOP_H
#define AMD_GOP_H

#include <Uefi.h>

typedef struct {
  EFI_HANDLE Handle;
  EFI_PHYSICAL_ADDRESS FrameBufferBase;
  UINTN FrameBufferSize;
  UINT32 ModeNumber;
  BOOLEAN Valid;
} AMD_GOP_SNAPSHOT;

EFI_STATUS
EFIAPI
CaptureAmdGop(IN EFI_HANDLE ImageHandle, OUT AMD_GOP_SNAPSHOT *Snapshot);

EFI_STATUS
EFIAPI
RelocateAmdGopFramebuffer(
  IN EFI_HANDLE ImageHandle,
  IN CONST AMD_GOP_SNAPSHOT *Snapshot
  );

VOID
EFIAPI
RestoreAmdGopFramebuffer(
  IN EFI_HANDLE ImageHandle,
  IN CONST AMD_GOP_SNAPSHOT *Snapshot
  );

#endif
