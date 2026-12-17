/*
 * Intel ACPI Component Architecture
 * AML/ASL+ Disassembler version 20260408 (32-bit version)
 * Copyright (c) 2000 - 2026 Intel Corporation
 * 
 * Disassembling to symbolic ASL+ operators
 *
 * Disassembly of I:/ACPI/ssdt.dat
 *
 * Original Table Header:
 *     Signature        "SSDT"
 *     Length           0x0000009C (156)
 *     Revision         0x01
 *     Checksum         0xEF
 *     OEM ID           "DELL"
 *     OEM Table ID     "st_ex"
 *     OEM Revision     0x00001000 (4096)
 *     Compiler ID      "INTL"
 *     Compiler Version 0x20050624 (537200164)
 */
DefinitionBlock ("", "SSDT", 1, "DELL", "st_ex", 0x00001000)
{
    External (_SB_.PCI0.ISA_.MOU_, DeviceObj)
    External (HACK, IntObj)

    Method (USES, 0, NotSerialized)
    {
        Noop
    }

    Scope (\)
    {
        Name (\_S0, Package (0x04)  // _S0_: S0 System State
        {
            Zero, 
            Zero, 
            Zero, 
            Zero
        })
        Name (\_S3, Package (0x04)  // _S3_: S3 System State
        {
            0x03, 
            0x03, 
            Zero, 
            Zero
        })
        Name (\_S4, Package (0x04)  // _S4_: S4 System State
        {
            Zero, 
            Zero, 
            Zero, 
            Zero
        })
        Name (\_S5, Package (0x04)  // _S5_: S5 System State
        {
            0x02, 
            0x02, 
            Zero, 
            Zero
        })
    }

    Scope (\_SB.PCI0.ISA.MOU)
    {
        Method (_PRW, 0, NotSerialized)  // _PRW: Power Resources for Wake
        {
            If (HACK)
            {
                Return (Package (0x02)
                {
                    0x08, 
                    0x03
                })
            }
            Else
            {
                Return (Package (0x02)
                {
                    0x08, 
                    0x05
                })
            }
        }
    }
}

