/*
 * Intel ACPI Component Architecture
 * AML/ASL+ Disassembler version 20260408 (32-bit version)
 * Copyright (c) 2000 - 2026 Intel Corporation
 * 
 * Disassembly of I:/ACPI/boot.dat
 *
 * ACPI Data Table [BOOT]
 *
 * Format: [HexOffset DecimalOffset ByteLength]  FieldName : FieldValue (in hex)
 */

[000h 0000 004h]                   Signature : "BOOT"    [Simple Boot Flag Table]
[004h 0004 004h]                Table Length : 00000028
[008h 0008 001h]                    Revision : 01
[009h 0009 001h]                    Checksum : 04
[00Ah 0010 006h]                      Oem ID : "DELL  "
[010h 0016 008h]                Oem Table ID : "B10K   "
[018h 0024 004h]                Oem Revision : 00000015
[01Ch 0028 004h]             Asl Compiler ID : "ASL "
[020h 0032 004h]       Asl Compiler Revision : 00000061

[024h 0036 001h]         Boot Register Index : 7A
[025h 0037 003h]                    Reserved : 000000

Raw Table Data: Length 40 (0x28)

    0000: 42 4F 4F 54 28 00 00 00 01 04 44 45 4C 4C 20 20  // BOOT(.....DELL  
    0010: 42 31 30 4B 20 20 20 00 15 00 00 00 41 53 4C 20  // B10K   .....ASL 
    0020: 61 00 00 00 7A 00 00 00                          // a...z...
