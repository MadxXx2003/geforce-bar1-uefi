# Experimental static PCI0._CRS candidate

Separate candidate based on original `acpi/dsdt.dsl`; original unchanged.

## Changes
- Narrow PCI0 bus-number range to 00-1F. Linux reported PCI0 00-7F overlapping separate root buses 20-3D and 3F-FF.
- Preserve PCI0 I/O 0D00-0EFF and add a separate I/O descriptor D000-DFFF for PCI3 / 00:07.0. The original parent I/O range did not contain the root port's observed D000-DFFF window.
- Hardcode PCI0 32-bit memory window E0000000-F7FFFFFF.
- Zero the unused DBF00000-DEFFFFFF descriptor, which overlaps E820 Reserved and had no child allocations in the supplied /proc/iomem.
- Add QWord prefetchable producer aperture 0000000300000000-00000004001FFFFF (length 0000000100200000), for intended 4 GiB BAR0 plus 2 MiB BAR2 placement.
- Hardcode observed legacy VGA/ROM and fixed chipset windows.

## Validation
**ASL compilation verified by the user with ACPICA iasl 20260408: 0 errors, 55 warnings, 95 remarks.** AML output was generated (22,244 bytes). The AML resource template has not yet been independently disassembled/inspected and has not been boot-tested. Inspect the generated AML and test only with the original DSDT available as a Clover/EFI fallback.

## Evidence
From Linux `pci=use_crs`:
- PCI0 I/O: 0000-0CF7 and 0D00-0EFF; memory A0000-FFFFF, E0000000-F7FFFFFF, DBF00000-DEFFFFFF, FF980000-FF980FFF, FF97C000-FF97FFFF, FED20000-FED9FFFF; buses 00-7F.
- PCI3 / 00:07.0: I/O D000-DFFF; memory F7C00000-F7DFFFFF; prefetchable E0000000-F01FFFFF.
- PCI3's D000-DFFF I/O window is outside PCI0's 0D00-0EFF I/O range.
- DBF00000-DEFFFFFF overlaps E820 Reserved DBE4DC00-DEFFFFFF.
- PCI0 bus range 00-7F overlaps separate root buses 20-3D and 3F-FF.

The QWord aperture is only a parent resource declaration. Windows must still program PCI3's 64-bit prefetchable bridge window and assign the GPU BARs; this DSDT does not resize BARs or program PCI config registers.
