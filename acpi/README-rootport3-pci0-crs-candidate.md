# Experimental PCI0._CRS candidate — current RX 570 Root Port 3 path

This is a separate candidate. It does **not** overwrite the older
`dsdt-pci0-static-candidate.dsl` (the earlier Root Port 7 / `00:07.0`
experiment).

## Current target topology

- PCI root bridge: `\_SB.PCI0`
- Upstream bridge: `00:03.0` (Intel 5520 Root Port 3)
- Secondary bus: `03`
- GPU: `03:00.0` (XFX RX 570)
- HDMI audio: `03:00.1`

## Resource target represented

This candidate retains the prior static PCI0 resource template and changes
the 64-bit prefetchable QWordMemory aperture to match the current Linux
forced-allocation map:

| Resource | Start | End | Size |
|---|---:|---:|---:|
| PCI0 bus numbers | 00 | 1F | 32 buses |
| Root Port 3 I/O window | D000 | DFFF | 4 KiB |
| Root Port 3 non-prefetchable MMIO | DC000000 | DC0FFFFF | 1 MiB |
| PCI0 64-bit prefetchable parent aperture | 0000000300000000 | 000000047FFFFFFF | 6 GiB |
| RX 570 BAR0 target | 0000000300000000 | 00000003FFFFFFFF | 4 GiB |
| RX 570 BAR2 target | 0000000400000000 | 00000004001FFFFF | 2 MiB |

The 64-bit descriptor's minimum is 12 GiB, maximum is 18 GiB minus one,
and length is `0x180000000`. The descriptor is marked prefetchable and
64-bit, matching the parent aperture required for the Root Port 3 target.

The existing fixed/legacy descriptors in the template are retained. The
Root Port 3 non-prefetchable window is expected to sit within the existing
PCI0 non-prefetchable resources; this candidate does not resize or program
the Root Port's PCI configuration registers.

## Scope and limitations

- The old Root Port 7-specific `PCI7._CRS` method elsewhere in the DSDT is
  left untouched; it is not the active GPU path in the current topology.
- This file changes the parent `PCI0._CRS` resource declaration only.
- It does not program `00:03.0`, the GPU BARs, or the GPU ReBAR control.
- It does not update Clover's EFI root-bridge resource descriptors or GCD
  allocations.
- The source map was produced with Linux `pci=nocrs,realloc=on`; it is a
  useful target map, not proof that firmware or Windows will accept it.
- The candidate has **not** been compiled, independently disassembled,
  checksum-verified as AML, or boot-tested as part of this commit.
- Do not install it as the active DSDT yet. Keep the original firmware DSDT
  available as a recovery fallback.

## Validation required before hardware use

1. Compile with ACPICA `iasl` and resolve any errors.
2. Disassemble the resulting AML and verify the PCI0 resource descriptor
   boundaries, flags, checksums, and the exact 12–18 GiB aperture.
3. Compare every retained PCI0 resource against the machine's actual
   firmware `_CRS`, E820 map, and Clover/GCD reservations.
4. Confirm that Clover's root-bridge resource descriptors agree with this
   `_CRS`; then test from a reversible EFI/ACPI handoff with a fallback.

