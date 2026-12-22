// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef AMD_GOP_H
#define AMD_GOP_H

#include <Uefi.h>
#include <Protocol/GraphicsOutput.h>

typedef struct {
  EFI_HANDLE AgentHandle;
  EFI_HANDLE GopHandle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  EFI_PHYSICAL_ADDRESS OldBar0Base;
  UINT64 OldBar0Size;
  EFI_PHYSICAL_ADDRESS OriginalFrameBufferBase;
  UINTN FrameBufferSize;
  BOOLEAN Captured;
  BOOLEAN Relocated;
} AMD_GOP_FRAMEBUFFER_CONTEXT;

/*
 * Keep the existing RX 570 GOP instance connected. Capture its framebuffer
 * location before BAR0 changes, then publish the same offset in the new BAR0.
 */
EFI_STATUS EFIAPI CaptureAmdGopFramebuffer(
  IN EFI_HANDLE AgentHandle,
  IN EFI_HANDLE Controller,
  IN EFI_PHYSICAL_ADDRESS OldBar0Base,
  IN UINT64 OldBar0Size,
  OUT AMD_GOP_FRAMEBUFFER_CONTEXT *Context
  );

EFI_STATUS EFIAPI RelocateAmdGopFramebuffer(
  IN AMD_GOP_FRAMEBUFFER_CONTEXT *Context,
  IN EFI_PHYSICAL_ADDRESS NewBar0Base,
  IN UINT64 NewBar0Size
  );

EFI_STATUS EFIAPI RestoreAmdGopFramebuffer(
  IN AMD_GOP_FRAMEBUFFER_CONTEXT *Context
  );

EFI_STATUS EFIAPI VerifyAmdGopFramebuffer(
  IN EFI_HANDLE AgentHandle,
  IN EFI_HANDLE Controller,
  IN EFI_PHYSICAL_ADDRESS ExpectedApertureBase,
  IN UINT64 ExpectedApertureSize
  );

VOID EFIAPI ReleaseAmdGopFramebufferContext(
  IN AMD_GOP_FRAMEBUFFER_CONTEXT *Context
  );

#endif
