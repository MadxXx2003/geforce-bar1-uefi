# T7500 RX 570 PCI map + ACPI handoff experiment

Experimental UEFI applications for the Dell Precision T7500 (legacy BIOS; Clover supplies UEFI).

## Active hardware path

`\_SB.PCI0` -> PCI `00:03.0` Intel 5520 Root Port 3 -> bus 03 -> `03:00.0` XFX RX 570 + `03:00.1` HDMI audio. The separate `\_SB.PCI7` root bridge is not modified.

## Two-stage EFI flow

1. `GeForceBar1Uefi.efi` performs the guarded Root Port 3 / RX 570 / HDMI-audio PCI configuration transaction.
2. Only after that succeeds, it loads `\EFI\T7500\T7500AcpiOverride.efi` from the same filesystem.
3. The ACPI app validates the embedded DSDT AML, clones the firmware RSDP/XSDT/RSDT/FADT, redirects both FADT DSDT pointers to the embedded DSDT, replaces the FADT pointer in both root tables, recalculates checksums, and installs the private ACPI roots.
4. The ACPI child logs the original and replacement ACPI roots, verifies the live EFI configuration-table pointers, cloned FADT entry, both FADT DSDT pointers, and table checksums, then returns to the parent.
5. The parent searches all EFI Simple File System handles for `\\EFI\\Microsoft\\Boot\\bootmgfw.efi` and starts Windows Boot Manager directly. If the ACPI stage fails, Windows boot is suppressed.

## DSDT change

The embedded DSDT is derived from the original firmware `acpi/dsdt.dsl`. It modifies the existing `\_SB.PCI0._CRS` method and extends its existing `MEMP` resource buffer; it does not add a duplicate `_CRS` method or replace the rest of the firmware DSDT. The appended producer descriptors advertise:
- I/O D000-DFFF
- non-prefetchable MMIO DC000000-DC0FFFFF
- 64-bit prefetchable MMIO 0000000300000000-000000047FFFFFFF (12-18 GiB)

The existing PCI0 bus-number, I/O, memory, and dynamic resource logic remains in place. The separate PCI7 root bridge is untouched.

The Linux reference used `pci=nocrs,realloc=on,resource_alignment=32@0000:00:03.0`; it is a target allocation, not proof of Windows acceptance or of matching UEFI GCD reservations. This remains an experimental test, not a guaranteed Code 12 fix.

## Build and install

GitHub Actions builds a current ACPICA compiler, compiles the DSDT, disassembles the AML for verification, embeds it, then builds both EFI apps.

Place both EFI files on a FAT volume visible to Clover:

    \EFI\T7500\GeForceBar1Uefi.efi
    \EFI\T7500\T7500AcpiOverride.efi

Run the parent app from Clover. Both stages append diagnostics to `bar1-log.txt` on the parent application volume. A successful ACPI self-check triggers direct Windows Boot Manager chainloading; if it returns, the log records the status and control returns to Clover. Keep the original firmware ACPI path and a recovery boot option available.
