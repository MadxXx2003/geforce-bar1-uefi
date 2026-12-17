/*
 * Intel ACPI Component Architecture
 * AML/ASL+ Disassembler version 20260408 (32-bit version)
 * Copyright (c) 2000 - 2026 Intel Corporation
 * 
 * Disassembly of I:/ACPI/hpet.dat
 *
 * ACPI Data Table [HPET]
 *
 * Format: [HexOffset DecimalOffset ByteLength]  FieldName : FieldValue (in hex)
 */

[000h 0000 004h]                   Signature : "HPET"    [High Precision Event Timer Table]
[004h 0004 004h]                Table Length : 00000038
[008h 0008 001h]                    Revision : 01
[009h 0009 001h]                    Checksum : 0E
[00Ah 0010 006h]                      Oem ID : "DELL  "
[010h 0016 008h]                Oem Table ID : "B10K   "
[018h 0024 004h]                Oem Revision : 00000015
[01Ch 0028 004h]             Asl Compiler ID : "ASL "
[020h 0032 004h]       Asl Compiler Revision : 00000061

[024h 0036 004h]           Hardware Block ID : 8086A301

[028h 0040 00Ch]        Timer Block Register : [Generic Address Structure]
[028h 0040 001h]                    Space ID : 00 [SystemMemory]
[029h 0041 001h]                   Bit Width : 00
[02Ah 0042 001h]                  Bit Offset : 00
[02Bh 0043 001h]        Encoded Access Width : 00 [Undefined/Legacy]
[02Ch 0044 008h]                     Address : 00000000FED00000

[034h 0052 001h]             Sequence Number : 00
[035h 0053 002h]         Minimum Clock Ticks : 03E8
[037h 0055 001h]       Flags (decoded below) : 00
                             4K Page Protect : 0
                            64K Page Protect : 0

Raw Table Data: Length 56 (0x38)

    0000: 48 50 45 54 38 00 00 00 01 0E 44 45 4C 4C 20 20  // HPET8.....DELL  
    0010: 42 31 30 4B 20 20 20 00 15 00 00 00 41 53 4C 20  // B10K   .....ASL 
    0020: 61 00 00 00 01 A3 86 80 00 00 00 00 00 00 D0 FE  // a...............
    0030: 00 00 00 00 00 E8 03 00                          // ........
