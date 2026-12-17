// SPDX-License-Identifier: GPL-3.0-or-later
/** Rebind Clover's own BIOS video driver. This file does not implement GOP. */
#include <Uefi.h>
#include <Protocol/PciIo.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/DevicePath.h>
#include <Protocol/DriverBinding.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/BaseMemoryLib.h>
#include "AmdGop.h"
#include "Bar1Log.h"

#define AMD_GOP_VENDOR_ID  0x1002
#define AMD_GOP_DEVICE_ID  0x67DF
#define AMD_GOP_BUS        4
#define AMD_GOP_DEVICE     0
#define AMD_GOP_FUNCTION   0
#define OLD_BAR0_BASE      0x00000000E0000000ULL
#define OLD_BAR0_SIZE      0x0000000010000000ULL

STATIC EFI_STATUS
OpenAmdGop(
  IN EFI_HANDLE Agent,
  OUT EFI_HANDLE *GopHandle,
  OUT EFI_GRAPHICS_OUTPUT_PROTOCOL **Gop
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count, Index;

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
    UINTN Segment, Bus, Device, Function;
    UINT32 Id;
    BOOLEAN Match;

    Candidate = NULL; Path = NULL; PciIo = NULL; PciHandle = NULL; Match = FALSE;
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
      if (!EFI_ERROR(Status)) {
        Status = gBS->OpenProtocol(PciHandle, &gEfiPciIoProtocolGuid,
                                   (VOID **)&PciIo, Agent, NULL,
                                   EFI_OPEN_PROTOCOL_GET_PROTOCOL);
        if (!EFI_ERROR(Status)) {
          Status = PciIo->GetLocation(PciIo, &Segment, &Bus, &Device, &Function);
          if (!EFI_ERROR(Status) && Segment == 0 && Bus == AMD_GOP_BUS &&
              Device == AMD_GOP_DEVICE && Function == AMD_GOP_FUNCTION) {
            Status = PciIo->Pci.Read(PciIo, EfiPciIoWidthUint32, 0, 1, &Id);
            if (!EFI_ERROR(Status) && (UINT16)Id == AMD_GOP_VENDOR_ID &&
                (UINT16)(Id >> 16) == AMD_GOP_DEVICE_ID) Match = TRUE;
          }
        }
        if (PciIo != NULL)
          gBS->CloseProtocol(PciHandle, &gEfiPciIoProtocolGuid, Agent, NULL);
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

STATIC VOID
CloseAmdGop(IN EFI_HANDLE Agent, IN EFI_HANDLE Handle)
{
  if (Handle != NULL)
    gBS->CloseProtocol(Handle, &gEfiGraphicsOutputProtocolGuid, Agent, NULL);
}

/*
 * Match the BY_DRIVER owner of the GPU's PCI I/O protocol to its Driver
 * Binding instance. This finds the driver already managing this controller,
 * rather than guessing from all drivers that might claim VGA compatibility.
 */
STATIC EFI_STATUS
FindBoundVideoDriver(
  IN EFI_HANDLE Agent,
  IN EFI_HANDLE Controller,
  OUT AMD_GOP_DRIVER_CONTEXT *Context
  )
{
  EFI_STATUS Status;
  EFI_OPEN_PROTOCOL_INFORMATION_ENTRY *Info;
  UINTN InfoCount, I, J, BindingCount, Matches;
  EFI_HANDLE *BindingHandles;
  EFI_DRIVER_BINDING_PROTOCOL *Binding;

  Info = NULL; InfoCount = 0; BindingHandles = NULL; BindingCount = 0; Matches = 0;
  Status = gBS->OpenProtocolInformation(Controller, &gEfiPciIoProtocolGuid,
                                        &Info, &InfoCount);
  if (EFI_ERROR(Status)) return Status;
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiDriverBindingProtocolGuid,
                                   NULL, &BindingCount, &BindingHandles);
  if (EFI_ERROR(Status)) {
    FreePool(Info);
    return Status;
  }

  for (I = 0; I < InfoCount; ++I) {
    if ((Info[I].Attributes & EFI_OPEN_PROTOCOL_BY_DRIVER) == 0 ||
        Info[I].ControllerHandle != Controller) continue;
    for (J = 0; J < BindingCount; ++J) {
      Binding = NULL;
      Status = gBS->OpenProtocol(BindingHandles[J], &gEfiDriverBindingProtocolGuid,
                                (VOID **)&Binding, Agent, NULL,
                                EFI_OPEN_PROTOCOL_GET_PROTOCOL);
      if (EFI_ERROR(Status) || Binding == NULL) continue;
      if (Binding->DriverBindingHandle == Info[I].AgentHandle &&
          Binding->ImageHandle != NULL && Binding->Start != NULL &&
          Binding->Stop != NULL) {
        ++Matches;
        if (Matches == 1) {
          Context->BindingHandle = BindingHandles[J];
          Context->Binding = Binding;
          Context->DriverImageHandle = Binding->ImageHandle;
        } else {
          gBS->CloseProtocol(BindingHandles[J], &gEfiDriverBindingProtocolGuid,
                             Agent, NULL);
        }
      } else {
        gBS->CloseProtocol(BindingHandles[J], &gEfiDriverBindingProtocolGuid,
                           Agent, NULL);
      }
      if (Matches > 1) break;
    }
    if (Matches > 1) break;
  }

  FreePool(BindingHandles);
  FreePool(Info);
  if (Matches != 1) {
    if (Context->BindingHandle != NULL)
      gBS->CloseProtocol(Context->BindingHandle, &gEfiDriverBindingProtocolGuid,
                         Agent, NULL);
    SetMem(Context, sizeof(*Context), 0);
    return (Matches == 0) ? EFI_NOT_FOUND : EFI_COMPROMISED_DATA;
  }

  Context->AgentHandle = Agent;
  Context->ControllerHandle = Controller;
  Bar1LogPrint(L"AMD GOP: active driver binding=%p image=%p version=0x%08x\n",
               Context->BindingHandle, Context->DriverImageHandle,
               Context->Binding->Version);
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI
DisconnectAmdGopDriver(
  IN EFI_HANDLE Agent,
  IN EFI_HANDLE Controller,
  OUT AMD_GOP_DRIVER_CONTEXT *Context
  )
{
  EFI_STATUS Status;
  EFI_HANDLE OldHandle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *OldGop;
  BOOLEAN ContextReady;
  BOOLEAN GopPresent;

  if (Context == NULL || Controller == NULL) return EFI_INVALID_PARAMETER;
  ContextReady = (Context->Binding != NULL &&
                  Context->ControllerHandle == Controller &&
                  Context->AgentHandle == Agent);

  if (!ContextReady) {
    SetMem(Context, sizeof(*Context), 0);
    Status = OpenAmdGop(Agent, &OldHandle, &OldGop);
    if (EFI_ERROR(Status)) return Status;
    if (OldGop->Mode == NULL || OldGop->Mode->Info == NULL ||
        OldGop->Mode->FrameBufferSize == 0) {
      CloseAmdGop(Agent, OldHandle);
      return EFI_COMPROMISED_DATA;
    }
    Bar1LogPrint(L"AMD GOP: current Clover instance=%p mode=%u framebuffer=0x%016Lx size=0x%Lx\n",
                 OldHandle, OldGop->Mode->Mode,
                 OldGop->Mode->FrameBufferBase,
                 (UINT64)OldGop->Mode->FrameBufferSize);
    CloseAmdGop(Agent, OldHandle);

    Status = FindBoundVideoDriver(Agent, Controller, Context);
    if (EFI_ERROR(Status)) return Status;
  }

  // A failed ConnectController may have left the parent driver bound even
  // when it did not finish creating a GOP child. Always ask UEFI to Stop it;
  // EFI_NOT_FOUND is benign only when no GOP child exists.
  Status = OpenAmdGop(Agent, &OldHandle, &OldGop);
  if (Status == EFI_NOT_FOUND && Context->Disconnected) {
    Status = gBS->DisconnectController(Controller, Context->DriverImageHandle, NULL);
    if (Status == EFI_NOT_FOUND) return EFI_SUCCESS;
    if (EFI_ERROR(Status)) return Status;
    Context->Disconnected = TRUE;
    return EFI_SUCCESS;
  }
  if (EFI_ERROR(Status) && Status != EFI_NOT_FOUND) return Status;
  GopPresent = !EFI_ERROR(Status);
  if (GopPresent) CloseAmdGop(Agent, OldHandle);

  Bar1LogEvent(L"AMD GOP: disconnecting Clover video driver; its Stop() removes the GOP child");
  Status = gBS->DisconnectController(Controller, Context->DriverImageHandle, NULL);
  Bar1LogStatus(L"AMD GOP: DisconnectController", Status);
  if (Status == EFI_NOT_FOUND && !GopPresent) {
    Context->Disconnected = TRUE;
    return EFI_SUCCESS;
  }
  if (EFI_ERROR(Status)) return Status;
  Context->Disconnected = TRUE;

  Status = OpenAmdGop(Agent, &OldHandle, &OldGop);
  if (!EFI_ERROR(Status)) {
    CloseAmdGop(Agent, OldHandle);
    Bar1LogPrint(L"AMD GOP: GOP child remains after successful disconnect\n");
    return EFI_DEVICE_ERROR;
  }
  if (Status != EFI_NOT_FOUND) return Status;
  Bar1LogEvent(L"AMD GOP: Clover GOP child removed; private mode state discarded");
  return EFI_SUCCESS;
}

EFI_STATUS EFIAPI
ConnectAmdGopDriver(IN AMD_GOP_DRIVER_CONTEXT *Context)
{
  EFI_STATUS Status;
  EFI_HANDLE DriverImageList[2];

  if (Context == NULL || Context->Binding == NULL ||
      Context->ControllerHandle == NULL || Context->DriverImageHandle == NULL)
    return EFI_INVALID_PARAMETER;
  if (!Context->Disconnected) return EFI_ALREADY_STARTED;

  DriverImageList[0] = Context->DriverImageHandle;
  DriverImageList[1] = NULL;
  Bar1LogEvent(L"AMD GOP: asking UEFI to Start the same Clover video driver");
  Status = gBS->ConnectController(Context->ControllerHandle,
                                  DriverImageList, NULL, TRUE);
  Bar1LogStatus(L"AMD GOP: ConnectController", Status);
  if (!EFI_ERROR(Status)) Context->Disconnected = FALSE;
  return Status;
}

EFI_STATUS EFIAPI
VerifyAmdGopFramebuffer(
  IN EFI_HANDLE Agent,
  IN EFI_PHYSICAL_ADDRESS ApertureBase,
  IN UINT64 ApertureSize
  )
{
  EFI_STATUS Status;
  EFI_HANDLE Handle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  UINT64 ApertureEnd;
  BOOLEAN InAperture;

  /*
   * Diagnostic only: a framebuffer outside the relocated BAR must not reject
   * the PCI transaction. Windows will provide the post-remap test.
   */
  Handle = NULL;
  Gop = NULL;
  Status = OpenAmdGop(Agent, &Handle, &Gop);
  if (EFI_ERROR(Status)) {
    Bar1LogPrint(L"AMD GOP DIAGNOSTIC: no RX 570 GOP child after reconnect: %r; not blocking Windows boot.\n",
                 Status);
    return EFI_SUCCESS;
  }

  if (Gop->Mode == NULL || Gop->Mode->Info == NULL) {
    Bar1LogEvent(L"AMD GOP DIAGNOSTIC: GOP child exists but mode information is incomplete; not blocking Windows boot");
    CloseAmdGop(Agent, Handle);
    return EFI_SUCCESS;
  }

  InAperture = FALSE;
  if (ApertureSize != 0 && ApertureBase <= MAX_UINT64 - ApertureSize) {
    ApertureEnd = ApertureBase + ApertureSize;
    if (Gop->Mode->FrameBufferSize != 0 &&
        Gop->Mode->FrameBufferBase >= ApertureBase &&
        Gop->Mode->FrameBufferBase < ApertureEnd &&
        Gop->Mode->FrameBufferSize <= ApertureEnd - Gop->Mode->FrameBufferBase) {
      InAperture = TRUE;
    }
  }

  Bar1LogPrint(L"AMD GOP DIAGNOSTIC ONLY: handle=%p mode=%u %ux%u framebuffer=0x%016Lx size=0x%Lx target-aperture=0x%016Lx size=0x%Lx address-check=%s (non-fatal)\n",
               Handle, Gop->Mode->Mode,
               Gop->Mode->Info->HorizontalResolution,
               Gop->Mode->Info->VerticalResolution,
               Gop->Mode->FrameBufferBase,
               (UINT64)Gop->Mode->FrameBufferSize,
               ApertureBase, ApertureSize,
               InAperture ? L"inside" : L"outside");
  CloseAmdGop(Agent, Handle);
  return EFI_SUCCESS;
}

VOID EFIAPI
ReleaseAmdGopDriverContext(IN AMD_GOP_DRIVER_CONTEXT *Context)
{
  if (Context == NULL) return;
  if (Context->BindingHandle != NULL && Context->AgentHandle != NULL)
    gBS->CloseProtocol(Context->BindingHandle, &gEfiDriverBindingProtocolGuid,
                       Context->AgentHandle, NULL);
  SetMem(Context, sizeof(*Context), 0);
}
