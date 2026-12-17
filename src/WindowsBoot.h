// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef WINDOWS_BOOT_H
#define WINDOWS_BOOT_H

#include <Uefi.h>

EFI_STATUS
EFIAPI
WindowsBootChainload (
  IN EFI_HANDLE ParentImageHandle
  );

#endif
