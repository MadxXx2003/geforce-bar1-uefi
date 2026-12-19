// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef T7500_LEGACY_PAGE_PROTECT_H
#define T7500_LEGACY_PAGE_PROTECT_H

#include <Uefi.h>

EFI_STATUS
EFIAPI
LegacyInspectIdentityRange(
  IN EFI_PHYSICAL_ADDRESS Base,
  IN UINT64 Length,
  OUT BOOLEAN *AllMapped,
  OUT BOOLEAN *AllWritable
  );

EFI_STATUS
EFIAPI
LegacyProtectIdentityRange(
  IN EFI_PHYSICAL_ADDRESS Base,
  IN UINT64 Length,
  OUT UINTN *ProtectedPages,
  OUT UINTN *AlreadyAbsentPages
  );


EFI_STATUS
EFIAPI
LegacyRemapIdentityRange(
  IN EFI_PHYSICAL_ADDRESS Base,
  IN UINT64 Length,
  IN EFI_PHYSICAL_ADDRESS ShadowBase
  );
#endif
