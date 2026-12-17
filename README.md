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

## GOP driver status

This branch adds a separate resident `AmdRx570GopDxe.efi` UEFI driver. It
uses the RX 570's legacy VBE BIOS to enumerate 32-bit linear-framebuffer modes
and publishes those modes through `EFI_GRAPHICS_OUTPUT_PROTOCOL`. It is
restricted to PCI function `0000:04:00.0` (1002:67DF); it does not bind to
HDMI audio function `04:00.1`.

Clover must load `AmdRx570GopDxe.efi` before launching
`GeForceBar1Uefi.efi`. The driver initially declines the GPU because BAR0
still has its original address. After the remap transaction, the application
calls `ConnectController()` on only the RX 570 endpoint. The resident driver
then checks the relocated BAR0 and attempts to install GOP.

The driver uses PCI I/O memory reads/writes for GOP BLT operations and the
VBE INT 10h thunk for mode setting. It does not assume that a C pointer to
the 64-bit framebuffer is directly mapped by Clover.

**This is an initial implementation, not yet a validated release.** A
successful build or protocol installation does not prove that the T7500 BIOS
will permit VBE mode setting after relocation, that the LFB is electrically
usable, or that Clover's console switches to this GOP. Verify the log's
`RX 570 GOP installed` entry and test QueryMode/SetMode/BLT before relying
on it. Keep the existing Clover video driver enabled as a fallback.

### Clover setup

1. For Clover r4986 and newer, copy `AmdRx570GopDxe.efi` into
   `EFI/CLOVER/drivers/UEFI`. Older Clover revisions use
   `EFI/CLOVER/drivers64UEFI`.
2. Ensure the driver is not listed under Clover's `DisableDrivers` setting.
   Clover normally scans the appropriate UEFI driver directory.
3. Keep the existing Clover video driver enabled for recovery.
4. Run `GeForceBar1Uefi.efi` after Clover has loaded its drivers.
5. Check `bar1-log.txt` for the post-remap connection and GOP installation
   messages.

The driver must be loaded before the remap application; loading it afterward
will not provide the intended automatic reconnect path unless the GPU is
explicitly reconnected.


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
