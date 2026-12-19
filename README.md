# T7500 RX 570 PCI map + ACPI handoff experiment

Experimental UEFI applications for the Dell Precision T7500 (legacy BIOS; Clover supplies UEFI).

## Active hardware path

`\_SB.PCI0` -> PCI `00:03.0` Intel 5520 Root Port 3 -> bus 03 -> `03:00.0` XFX RX 570 + `03:00.1` HDMI audio. The separate `PCI7` root bridge is not modified.

## Two-stage EFI flow

1. `GeForceBar1Uefi.efi` performs the guarded Root Port 3 / RX 570 / HDMI-audio PCI configuration transaction.
2. Only after that succeeds, it loads `\EFI\T7500\T7500AcpiOverride.efi` from the same filesystem.
3. The ACPI app validates the embedded DSDT AML, clones the firmware RSDP/XSDT/RSDT/FADT, redirects both FADT DSDT pointers to the embedded DSDT, replaces the FADT pointer in both root tables, recalculates checksums, and installs the private ACPI roots.
4. The child returns to Clover. The parent does not chainload Windows.

## DSDT change

The embedded DSDT is derived from the original firmware `acpi/dsdt.dsl`. It adds `PCI0._CRS` inside the actual `\_SB.PCI0` root bridge, while leaving `\_SB.PCI7` untouched. The resource descriptors advertise bus 00-1F, I/O D000-DFFF (plus the existing 0D00-0EFF window), the 32-bit E0000000-F7FFFFFF aperture, the DC000000-DC0FFFFF non-prefetchable window, and the 64-bit prefetchable 12-18 GiB aperture for the Root Port 3 target map.

The Linux reference used `pci=nocrs,realloc=on,resource_alignment=32@0000:00:03.0`; it is a target allocation, not proof of Windows acceptance or of matching UEFI GCD reservations. This remains an experimental test, not a guaranteed Code 12 fix.

## Install layout

Place both EFI files on a FAT volume visible to Clover:

    \EFI\T7500\GeForceBar1Uefi.efi
    \EFI\T7500\T7500AcpiOverride.efi

Run the parent app from Clover, review both logs, then return to Clover and select Windows manually. Keep the original firmware ACPI path and a recovery boot option available.
