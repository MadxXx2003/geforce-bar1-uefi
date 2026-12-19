# T7500 RX 570 Linux PCI resource-map emulation

Experimental Clover UEFI application for the legacy-BIOS Dell Precision T7500.
Clover supplies the UEFI environment; the application returns to Clover after
programming and read-back verification. It does not chainload an operating
system.

## Current physical topology and Linux target

The current test card is in the Slot #2 path:

`PCI0 (segment 0, bus 00) -> 00:03.0 (Intel 5520 Root Port 3, 8086:340A)
-> bus 03 -> 03:00.0 RX 570 + 03:00.1 HDMI audio`.

Root Port 7 at `00:07.0` is empty in this topology and is not modified.

The reference audit is
[`logs/t7500-pcie-audit.txt`](https://github.com/MadxXx2003/geforce-bar1-uefi/blob/amd-rx570-global-resource-audit/logs/t7500-pcie-audit.txt).
That Linux boot used `pci=nocrs,realloc=on,resource_alignment=32@0000:00:03.0`.
It therefore records Linux's forced/reallocated target, not the untouched
firmware allocation or proof that Windows will accept the map.

| Function | Resource | Linux target |
|---|---|---|
| Root Port 3 | Bus numbers | primary 00, secondary 03, subordinate 03 |
| Root Port 3 | I/O window | 0000D000-0000DFFF |
| Root Port 3 | Non-prefetchable MMIO | DC000000-DC0FFFFF (1 MiB) |
| Root Port 3 | 64-bit prefetchable MMIO | 300000000-47FFFFFFF (6 GiB) |
| RX 570 | BAR0 | 4 GiB at 300000000 |
| RX 570 | BAR2 | 2 MiB at 400000000 |
| RX 570 | BAR4 | I/O at DC00 |
| RX 570 | BAR5 | 256 KiB at DC000000 |
| HDMI audio | BAR0 | 16 KiB at DC040000 |

For the 12-GiB through 18-GiB prefetchable aperture, the bridge register
encoding is low dword `0x7FF10001`, upper base `0x00000003`, and upper
limit `0x00000004`. The 1-MiB non-prefetchable window encoding is
`0xDC00DC00`; the 16-bit I/O window encoding is `0x0000D0D0`.

## Transaction safeguards

- Identifies and validates the exact PCI IDs and BDFs for Root Port 3, RX 570,
  and HDMI audio; it refuses the old Root Port 7 topology.
- Confirms BAR0 supports the 4-GiB ReBAR size and checks BAR attribute types.
- Captures original endpoint BARs, ReBAR control, bridge windows, and command
  registers dynamically; it does not assume the old Slot #4 BAR addresses are
  the Slot #2 firmware baseline.
- Disables GPU I/O and memory decoding, audio memory decoding, and bridge
  I/O/memory forwarding before changing resources.
- Programs BAR0, BAR2, BAR4, BAR5, audio BAR0, and only Root Port 3's I/O,
  non-prefetchable, and prefetchable windows.
- Reads back the complete target map before restoring the original command
  registers. It attempts rollback on any transaction failure.
- If rollback fails, do not chainboot; power-cycle and inspect the PCI state.

## Important Windows / ACPI limitation

This application writes PCI configuration-space BARs and Root Port 3 windows.
It does **not** modify the `PCI0` ACPI root bridge `_CRS`, Clover's root-bridge
resource descriptors, or the Windows resource allocator. The successful Linux
map was obtained while Linux ignored ACPI host-bridge windows. Consequently,
the application can reproduce the endpoint/bridge register map but cannot by
itself guarantee that Windows will reserve the 12-18-GiB prefetchable aperture
or resolve Code 12.

The ACPI root-bridge resource descriptors must be audited independently before
attempting to claim a Windows fix. Do not infer their contents from this
Linux-forced map.

## Build and test

GitHub Actions builds `GeForceBar1Uefi.efi`. Place the artifact on a FAT32
volume visible to Clover and launch it from Clover's UEFI Shell or app
browser. Review `bar1-log.txt` before booting Windows. The application returns
to Clover; Windows chainloading remains a separate, unimplemented step.

This is experimental firmware-level PCI programming. Keep a recovery path
available. Successful register read-back is not proof of OS resource acceptance.
