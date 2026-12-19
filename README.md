# T7500 RX 570 PCI map + ACPI handoff experiment

Experimental UEFI applications for the legacy-BIOS Dell Precision T7500.
Clover supplies the UEFI environment.

## Hardware scope

PCI0 -> 00:03.0 Intel 5520 Root Port 3 -> bus 03 -> 03:00.0 RX 570 +
03:00.1 HDMI audio. Root Port 7 at 00:07.0 is not modified.

The PCI transaction reproduces the Linux-forced map in the audit log:
https://github.com/MadxXx2003/geforce-bar1-uefi/blob/amd-rx570-global-resource-audit/logs/t7500-pcie-audit.txt
That Linux run used pci=nocrs,realloc=on,resource_alignment=32@0000:00:03.0.
It does not prove firmware advertised the same windows or that Windows accepts them.

## Two-stage EFI flow

1. GeForceBar1Uefi.efi performs the existing guarded Root Port 3 / RX 570 /
   HDMI-audio PCI transaction.
2. Only if that transaction succeeds, it loads
   \EFI\T7500\T7500AcpiOverride.efi from the same filesystem.
3. T7500AcpiOverride.efi creates a private RSDP and XSDT, copies the original
   XSDT table pointers, recalculates checksums, and installs new ACPI 2.0 and
   ACPI 1.0 configuration-table entries.
4. The child returns to the parent; the parent returns to Clover.

Neither application chainloads Windows.

## Stage-1 limitation

This is an ACPI handoff scaffold, NOT yet the Code 12 fix. The new XSDT points
to the original firmware table payloads. In particular, the DSDT and PCI0._CRS
are not modified in this commit. The app prints the table inventory so we can
inspect the FADT/DSDT topology before constructing a replacement DSDT.

The next stage must safely copy the DSDT and FADT, replace the FADT's DSDT
pointer with the copied DSDT, change only the proven PCI0 resource declaration
if required, validate checksums, and ensure all replacement tables remain
resident through OS handoff. Do not treat installation of a private RSDP/XSDT
as proof that Windows accepts the PCI resources. Do not boot Windows as a test
until the ACPI inventory and _CRS have been audited.

## Install layout

Place both EFI files on a FAT volume visible to Clover:

    \EFI\T7500\GeForceBar1Uefi.efi
    \EFI\T7500\T7500AcpiOverride.efi

Launch GeForceBar1Uefi.efi from Clover. Review bar1-log.txt and the ACPI
child output. Keep a recovery path available.
