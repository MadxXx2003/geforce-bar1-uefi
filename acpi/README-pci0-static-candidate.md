# PCI0 Root Port 3 ACPI resource candidate

Derived from the original `acpi/dsdt.dsl`; the original firmware dump remains unchanged.

## Change

Modifies the existing `\_SB.PCI0._CRS` method. It extends the existing `MEMP` resource buffer from `0x014A` to `0x01A2` and appends three producer descriptors before the EndTag:
- WordIO: D000-DFFF
- DWordMemory, non-prefetchable: DC000000-DC0FFFFF
- QWordMemory, prefetchable: 0000000300000000-000000047FFFFFFF (12-18 GiB, 6 GiB)

All original PCI0 resource descriptors and dynamic field updates remain at their original offsets. The existing bus-number range and original dynamic resources are preserved. No second `_CRS` is introduced. The separate `\_SB.PCI7` root bridge is untouched.

## Target topology

`\_SB.PCI0` -> PCI `00:03.0` Intel 5520 Root Port 3 -> bus 03 -> XFX RX 570 `03:00.0` + HDMI audio `03:00.1`.

The Linux reference used `pci=nocrs,realloc=on,resource_alignment=32@0000:00:03.0`. It is a target map, not proof that Windows will accept it or that Clover's UEFI GCD reservations match.

## Validation

Compile with current ACPICA `iasl`, disassemble the generated AML, and verify the three appended descriptors and EndTag. Do not test without the original firmware DSDT and a Clover recovery path available.
