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

## GOP driver status — paused

The experimental AmdRx570GopDxe.efi driver is retained in the source tree
for future work, but it is NOT part of the current test workflow and must
not be loaded by Clover. The remap application no longer searches for the
driver, disconnects any graphics controller, calls ConnectController(), or
attempts GOP takeover. It also skips the VBE / INT 10h diagnostic probe.

Keep Clover's existing graphics driver and console ownership unchanged. The
current test build is intended only to perform the narrow RX 570 / upstream
bridge PCI transaction and return to Clover. Windows ACPI resource validation
takes priority; GOP work will resume only after that path is verified.

## Build

Push to this branch and run **Actions → Build Clover AMD RX 570 UEFI application**.
The workflow builds both `GeForceBar1Uefi.efi` and
`AmdRx570GopDxe.efi` with EDK II and publishes them together as an Actions
artifact.

## Test

1. Download the Actions artifact.
2. Place both EFI files in locations visible to Clover; enable the GOP driver as described above.
3. Launch it from Clover's UEFI Shell or Clover's application/file browser.
4. Save the complete preflight output and log.

Do not run the NVIDIA branch's fixed-address transaction on this machine.

## Upstream references

- [TianoCore EDK II](https://github.com/tianocore/edk2)
- [Linux PCI resource allocation](https://github.com/torvalds/linux)
- [Original GeForce BAR1 research](https://github.com/noon-at-cgn/geforce-bar1-resize)
