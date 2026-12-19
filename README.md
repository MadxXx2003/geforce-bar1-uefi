# T7500 RX 570 Linux PCI resource-map emulation

Experimental Clover UEFI application for the legacy-BIOS Dell Precision T7500.
The transaction is based on the successful Linux allocation and is limited to
Root Port 7 (00:07.0), RX 570 (04:00.0), and HDMI audio (04:00.1).

## Target resource map

| Function | Resource | Target |
|---|---|---|
| Root Port 7 | Bus numbers | primary 00, secondary 04, subordinate 04 |
| Root Port 7 | I/O window | 0000D000-0000DFFF |
| Root Port 7 | Non-prefetchable MMIO | F7C00000-F7DFFFFF |
| Root Port 7 | 64-bit prefetchable MMIO | 300000000-47FFFFFFF |
| RX 570 | BAR0 | 4 GiB at 300000000 |
| RX 570 | BAR2 | 2 MiB at 400000000 |
| RX 570 | BAR4 | I/O at DC00 (unchanged) |
| RX 570 | BAR5 | 256 KiB at F7CC0000 |
| HDMI audio | BAR0 | 16 KiB at F7CBC000 |

The 64-bit prefetch-window encoding for the 12-GiB through 18-GiB aperture is
low dword 0x7FF10001, upper base 0x00000003, upper limit 0x00000004.
The limit field is 0x7FF in 1-MiB units; 0x00110001 is not the correct
encoding for this 6-GiB window.

## Transaction behavior

- Requires Intel 8086:340E at 00:07.0, AMD 1002:67DF at 04:00.0, and AMD
  1002:AAF0 at 04:00.1, plus bus numbering 00/04/04.
- Requires BAR0 ReBAR support for the 4-GiB selector (12).
- Accepts the captured starting endpoint BAR/ReBAR and prefetch-window state,
  or recognizes the exact target state and performs read-only verification.
- Snapshots touched BARs, ReBAR control, bridge windows, and endpoint command
  registers before writing.
- Disables GPU/audio memory decoding, resizes and relocates BAR0/BAR2/BAR5
  and audio BAR0, then programs only Root Port 7's three resource windows.
- Reads back the registers and checks the complete target map before
  restoring endpoint memory decoding.
- Verifies GPU/audio memory decoding is disabled before BAR changes and
  verifies both endpoint command registers are restored after the transaction.
- Attempts rollback on failure. If rollback fails, do not chainboot; power
  cycle and inspect the PCI state.
- Does not modify other bridges/devices, ACPI tables, root-bridge _CRS,
  Clover's root-bridge descriptors, or Windows resource descriptions.

## Important limitations

This reproduces the final PCI configuration-space assignments observed under
Linux. It does not reproduce Linux's global pci=nocrs/realloc=on enumeration
algorithm, host-bridge resource negotiation, ACPI _CRS changes, or OS-level
resource reservation. The Linux run ignored ACPI host-bridge windows; this
EFI application does not repair Clover's root-bridge descriptor list and
cannot guarantee Windows will accept the resulting map.

The Linux kernel log described the prefetch window as 64-bit while one lspci
rendering annotated it as 32-bit. This application writes the 64-bit
register encoding. Raw config-space validation is still required to confirm
the hardware's actual decode behavior.

## Build and test

GitHub Actions builds GeForceBar1Uefi.efi. Place the artifact on a FAT32
volume visible to Clover and launch it from Clover's UEFI Shell or app
browser. Review bar1-log.txt before booting an OS. The application returns
to Clover and does not automatically chainload Windows or Linux.

This is experimental firmware-level PCI programming. Keep a recovery path
available; successful register read-back alone does not prove OS acceptance.
