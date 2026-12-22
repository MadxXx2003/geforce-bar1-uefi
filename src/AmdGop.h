// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef AMD_GOP_H
#define AMD_GOP_H

#include <Uefi.h>
#include <Protocol/DriverBinding.h>

typedef struct {
  EFI_HANDLE ControllerHandle;
  EFI_HANDLE DriverImageHandle;
  EFI_HANDLE BindingHandle;
  EFI_HANDLE AgentHandle;
  EFI_DRIVER_BINDING_PROTOCOL *Binding;
  BOOLEAN Disconnected;
} AMD_GOP_DRIVER_CONTEXT;

EFI_STATUS EFIAPI DisconnectAmdGopDriver(
  IN EFI_HANDLE AgentHandle,
  IN EFI_HANDLE Controller,
  OUT AMD_GOP_DRIVER_CONTEXT *Context
  );
EFI_STATUS EFIAPI ConnectAmdGopDriver(
  IN AMD_GOP_DRIVER_CONTEXT *Context
  );
EFI_STATUS EFIAPI VerifyAmdGopFramebuffer(
  IN EFI_HANDLE AgentHandle,
  IN EFI_HANDLE Controller,
  IN EFI_PHYSICAL_ADDRESS ExpectedApertureBase,
  IN UINT64 ExpectedApertureSize
  );
VOID EFIAPI ReleaseAmdGopDriverContext(
  IN AMD_GOP_DRIVER_CONTEXT *Context
  );

#endif
