// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef AMD_VBE_H
#define AMD_VBE_H

#include <Uefi.h>

/*
 * Read-only VBE capability probe for the RX 570 after its BAR relocation.
 * This does not change video mode or install GOP.
 */
EFI_STATUS EFIAPI ProbeAmdVbeModes(
  IN EFI_PHYSICAL_ADDRESS OriginalBar0Base,
  IN UINT64 OriginalBar0Size,
  IN EFI_PHYSICAL_ADDRESS RelocatedBar0Base,
  IN UINT64 RelocatedBar0Size
  );

#endif
