# PCI0 Root Port 3 ACPI resource candidate

This candidate is derived from the original `acpi/dsdt.dsl` from the T7500 firmware dump. The original dump remains unchanged.

## Scope

- Adds `PCI0._CRS` to the actual `\_SB.PCI0` root bridge (UID 4, bus 00).
- Leaves the separate `\_SB.PCI7` root bridge and its children untouched.
- Advertises bus numbers 00-1F.
- Preserves the existing PCI0 I/O window 0D00-0EFF and adds D000-DFFF for Root Port 3.
- Keeps the documented 32-bit PCI0 memory aperture E0000000-F7FFFFFF.
- Adds the Root Port 3 non-prefetchable 1 MiB window DC000000-DC0FFFFF.
- Adds the 64-bit prefetchable producer aperture 0000000300000000-000000047FFFFFFF (12-18 GiB), length 0000000180000000 (6 GiB).

## Mapping target

This matches the Linux-forced Root Port 3 map for the XFX RX 570 and its HDMI audio function:
- `00:03.0` -> secondary/subordinate bus 03
- I/O D000-DFFF
- non-prefetchable MMIO DC000000-DC0FFFFF
- prefetchable MMIO 12-18 GiB

The Linux run used `pci=nocrs,realloc=on,resource_alignment=32@0000:00:03.0`. This is a target map, not proof that Windows will accept it or that firmware/GCD reservations agree.

## Validation status

The ASL source must compile with ACPICA `iasl`, then the generated AML must be disassembled and checked for the expected QWordMemory descriptor. It has not been hardware-tested. Keep the original firmware DSDT and a Clover recovery path available.
