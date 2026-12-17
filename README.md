# GeForce BAR1 UEFI — AMD RX 570 / Clover branch

This branch adds an AMD Polaris path for the XFX Radeon RX 570 (PCI ID
`1002:67DF`) in a Dell Precision T7500 that has legacy BIOS firmware.

## Execution environment

The T7500 does not provide native UEFI. The application is intended to be
launched by **Clover**, which supplies the UEFI application environment.
It does not assume that DXE GCD services or native motherboard UEFI resource
allocation services exist.

## AMD path status

The AMD path is intentionally separate from the NVIDIA Turing implementation:

- Finds the RX 570 by PCI vendor/device ID rather than assuming a BDF.
- Finds the closest enumerated upstream Type-1 PCI bridge from its bus range.
- Reads the standard PCIe Resizable BAR extended capability.
- Checks the BAR0 size bitmap for the 4-GiB selector (12).
- Reads BAR0's assigned base and checks whether the closest bridge's
  prefetchable window covers the current BAR0 range.
- Does not access NVIDIA private VSEC registers.
- Does not disconnect, disable, or remove USB-C/UCSI functions.
- Performs a narrowly scoped, reversible PCI transaction only when the
  discovered topology and original register values exactly match the captured
  T7500 baseline: GPU 04:00.0 and upstream bridge 00:07.0.
- Checks the UEFI memory map for collisions with the target BAR apertures.
- Disables only GPU memory decoding, selects 4-GiB BAR0, assigns BAR0/BAR2,
  programs only 00:07.0's 64-bit prefetchable window, verifies readback,
  then restores the original GPU command register.
- Attempts register rollback on any transaction failure. Logging switches to
  file-only before moving BAR0 because the active GOP framebuffer is backed
  by that BAR.
- Does not modify ACPI tables, other root bridges, the HDMI-audio function,
  or unrelated PCI devices.

This is an experimental firmware-level remap, not a guarantee that Clover's
root-bridge resource view or Windows ACPI _CRS descriptions agree with the
new aperture. The EFI memory-map collision check does not reserve a host-bridge
MMIO aperture. If Windows does not enumerate the card or reports a resource
conflict, capture bar1-log.txt and return to the ACPI/root-bridge resource
handoff. Do not treat a successful PCI config readback as proof that Windows
accepted the new resource map.

## GOP status and next implementation step

The current build still reconnects the Clover legacy-BIOS video driver after the BAR move. A successful ConnectController() or the existence of a GOP protocol does not prove that it exposes a usable RX 570 linear framebuffer; the observed 640x480 PixelBltOnly fallback is not a GPU-backed GOP. PCI remap success and display/GOP success are therefore reported separately.

The next implementation is a project-owned AMD GOP path, without forking or modifying Clover. Its first dependency is a self-contained legacy INT 10h/VBE thunk: Clover's own thunk implementation is private to its video driver and is not automatically callable by this application. The custom path must discover a VBE mode, request an LFB mode, translate a VBE framebuffer address only when it falls inside the captured original BAR0 aperture, and validate pitch, pixel format, framebuffer bounds, and access before publishing GOP. Until that exists and passes validation, the current GOP must be treated as fallback-only.

## Build

Push to this branch and run **Actions → Build Clover AMD RX 570 UEFI application**.
The workflow builds `GeForceBar1Uefi.efi` with EDK II and publishes it as an
Actions artifact.

## Test

1. Download the Actions artifact.
2. Place `GeForceBar1Uefi.efi` on a FAT32 volume visible to Clover.
3. Launch it from Clover's UEFI Shell or Clover's application/file browser.
4. Save the complete preflight output and log.

Do not run the NVIDIA branch's fixed-address transaction on this machine.

## Upstream references

- [TianoCore EDK II](https://github.com/tianocore/edk2)
- [Linux PCI resource allocation](https://github.com/torvalds/linux)
- [Original GeForce BAR1 research](https://github.com/noon-at-cgn/geforce-bar1-resize)
