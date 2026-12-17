# GeForce BAR1 UEFI — AMD RX 570 / Clover branch

This branch adds an AMD Polaris path for the XFX Radeon RX 570 (PCI ID
`1002:67DF`) in a Dell Precision T7500 with legacy BIOS firmware, using the RX 570 and Clover's UEFI environment.

## Execution environment

The T7500 does not provide native UEFI. The application is intended to be launched by **Clover**, which supplies the UEFI application environment. It does not assume that DXE GCD services or native motherboard UEFI resource-allocation services exist.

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
- Performs a read-only global resource-conflict audit before any PCI write: enumerates every PCI function and its assigned memory BARs via `EFI_PCI_IO_PROTOCOL.GetBarAttributes`, checks other bridges' memory and prefetchable forwarding windows, and scans the complete UEFI physical memory map against the full proposed 64-bit aperture `0x300000000–0x4001FFFFF`.
- Identifies the host root bridge that owns PCI `00:07.0` through `EFI_PCI_ROOT_BRIDGE_IO_PROTOCOL`, compares allocated QWORD memory windows from every root bridge for collisions, checks that the target root bridge covers the complete aperture, and rejects nonzero address-translation offsets. This is a read-only UEFI protocol query; it does not modify ACPI tables.
- Logs only actual intersections with the target aperture, the historical Windows-conflict ranges, the reported D000-DFFF I/O range, a missing host root-bridge aperture, or an incomplete scan that makes safe allocation impossible; unrelated non-overlapping allocations are not dumped.
- Refuses to begin the transaction if any existing PCI BAR, sibling bridge window, or blocking UEFI memory descriptor overlaps the proposed aperture.
- Disables only GPU memory decoding, selects 4-GiB BAR0, assigns BAR0/BAR2,
  programs only 00:07.0's 64-bit prefetchable window, verifies readback,
  then restores the original GPU command register.
- After the hardware writes and register readback, reruns the global PCI/root-bridge/UEFI-memory-map audit. The post-audit also verifies live RX 570 BAR0/BAR2 and ReBAR registers directly (rather than relying on the PCI driver's cached BAR map), validates that child non-prefetchable/prefetchable and I/O BARs fit Root Port 7's corresponding forwarding windows and checks the historically reported Windows memory ranges `0xDBF00000–0xDEFFFFFF` and `0xDF000000–0xDFFFFFFF`, plus the reported Root Port 7 I/O range `0xD000–0xDFFF`.
- Includes a guarded repair for the exact Root Port 7 non-prefetchable window `0xDFD00000–0xDFFFFFFF`: it is moved to Linux's `0xF7C00000–0xF7DFFFFF` only when the host root bridge covers that range, all downstream non-prefetchable BARs fit, and no unrelated PCI BAR/bridge or non-MMIO UEFI memory descriptor occupies it. The original register value is restored on rollback. Other low-memory conflicts are reported and prevent Windows chainloading rather than being blindly reassigned.
- On a successful post-audit, chainloads the active `Windows Boot Manager` BootOrder entry. If no usable NVRAM entry exists, it searches available EFI filesystems for `\\EFI\\Microsoft\\Boot\\bootmgfw.efi`. It does not alter BootOrder or BootNext.
- Attempts register rollback on any transaction failure. Logging switches to
  file-only before moving BAR0 because the active GOP framebuffer is backed
  by that BAR.
- Does not modify ACPI tables, other root bridges, the HDMI-audio function,
  or unrelated PCI devices.

This is an experimental firmware-level remap, not a guarantee that Clover's
root-bridge resource view or Windows ACPI _CRS descriptions agree with the
new aperture. The EFI memory-map collision check does not reserve a host-bridge
MMIO aperture. If the post-audit reports a remaining Windows-range or host-bridge conflict, Windows is deliberately not chainloaded. The EFI app cannot rewrite a completed host-bridge allocation phase; unresolved root-bridge aperture conflicts require an earlier firmware resource handoff. Do not treat a successful PCI config readback as proof that Windows accepted the new resource map. Do not treat a successful PCI config readback as proof that Windows
accepted the new resource map.

## GOP status and next implementation step

The current build still reconnects the Clover legacy-BIOS video driver after the BAR move. A successful ConnectController() or the existence of a GOP protocol does not prove that it exposes a usable RX 570 linear framebuffer; the observed 640x480 PixelBltOnly fallback is not a GPU-backed GOP. PCI remap success and display/GOP success are therefore reported separately.

A first project-owned component now probes the RX 570 legacy INT 10h/VBE interface using EDK II BaseLib's x64 16-bit thunk. It enumerates VBE modes read-only and logs linear-framebuffer candidates, translating the VBE-reported 32-bit framebuffer address only when it falls inside the captured original BAR0 aperture. It does not set a mode or publish GOP yet. The next stage is to request a selected LFB mode and validate the actual framebuffer before installing our own GOP. Until that exists and passes validation, the current GOP must be treated as fallback-only.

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
