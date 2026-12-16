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
- Does not write PCI configuration space in this initial Clover compatibility
  stage. If the RX 570 is not already at a verified 4-GiB BAR0 allocation,
  it fails closed and skips Windows chain-loading.

The last point is deliberate. The Linux test proved that the RX 570 can run
with a 4-GiB BAR0, but a Clover-launched UEFI application must also reserve
the host MMIO range and ensure Windows receives consistent PCI bridge/ACPI
resource descriptions. Simply changing the ReBAR selector or bridge registers
after Clover has enumerated PCI devices is not sufficient evidence that the
Windows handoff is safe. This branch does not yet perform that resource
reallocation.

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
