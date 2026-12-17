/*
 * Intel ACPI Component Architecture
 * AML/ASL+ Disassembler version 20260408 (32-bit version)
 * Copyright (c) 2000 - 2026 Intel Corporation
 * 
 * Disassembly of I:/ACPI/dmar.dat
 *
 * ACPI Data Table [DMAR]
 *
 * Format: [HexOffset DecimalOffset ByteLength]  FieldName : FieldValue (in hex)
 */

[000h 0000 004h]                   Signature : "DMAR"    [DMA Remapping Table]
[004h 0004 004h]                Table Length : 000000F8
[008h 0008 001h]                    Revision : 01
[009h 0009 001h]                    Checksum : BA
[00Ah 0010 006h]                      Oem ID : "DELL  "
[010h 0016 008h]                Oem Table ID : "B10K   "
[018h 0024 004h]                Oem Revision : 00000015
[01Ch 0028 004h]             Asl Compiler ID : "ASL "
[020h 0032 004h]       Asl Compiler Revision : 00000061

[024h 0036 001h]          Host Address Width : 27
[025h 0037 001h]                       Flags : 00
[026h 0038 00Ah]                    Reserved : 00 00 00 00 00 00 00 00 00 00

[030h 0048 002h]               Subtable Type : 0000 [Hardware Unit Definition]
[032h 0050 002h]                      Length : 0028

[034h 0052 001h]                       Flags : 00
[035h 0053 001h]        Size (decoded below) : 00
                          Size (pages, log2) : 0
[036h 0054 002h]          PCI Segment Number : 0000
[038h 0056 008h]       Register Base Address : 00000000DFFFE000

[040h 0064 001h]           Device Scope Type : 02 [PCI Bridge Device]
[041h 0065 001h]                Entry Length : 08
[042h 0066 001h]                       Flags : 00
[043h 0067 001h]                    Reserved : 00
[044h 0068 001h]              Enumeration ID : 00
[045h 0069 001h]              PCI Bus Number : 20

[046h 0070 002h]                    PCI Path : 03,00


[048h 0072 001h]           Device Scope Type : 02 [PCI Bridge Device]
[049h 0073 001h]                Entry Length : 08
[04Ah 0074 001h]                       Flags : 00
[04Bh 0075 001h]                    Reserved : 00
[04Ch 0076 001h]              Enumeration ID : 00
[04Dh 0077 001h]              PCI Bus Number : 20

[04Eh 0078 002h]                    PCI Path : 07,00


[050h 0080 001h]           Device Scope Type : 02 [PCI Bridge Device]
[051h 0081 001h]                Entry Length : 08
[052h 0082 001h]                       Flags : 00
[053h 0083 001h]                    Reserved : 00
[054h 0084 001h]              Enumeration ID : 00
[055h 0085 001h]              PCI Bus Number : 20

[056h 0086 002h]                    PCI Path : 09,00


[058h 0088 002h]               Subtable Type : 0000 [Hardware Unit Definition]
[05Ah 0090 002h]                      Length : 0010

[05Ch 0092 001h]                       Flags : 01
[05Dh 0093 001h]        Size (decoded below) : 00
                          Size (pages, log2) : 0
[05Eh 0094 002h]          PCI Segment Number : 0000
[060h 0096 008h]       Register Base Address : 00000000FEDC0000

[068h 0104 002h]               Subtable Type : 0001 [Reserved Memory Region]
[06Ah 0106 002h]                      Length : 0058

[06Ch 0108 002h]                    Reserved : 0000
[06Eh 0110 002h]          PCI Segment Number : 0000
[070h 0112 008h]                Base Address : 00000000DBE58000
[078h 0120 008h]         End Address (limit) : 00000000DBE6FFFF

[080h 0128 001h]           Device Scope Type : 01 [PCI Endpoint Device]
[081h 0129 001h]                Entry Length : 08
[082h 0130 001h]                       Flags : 00
[083h 0131 001h]                    Reserved : 00
[084h 0132 001h]              Enumeration ID : 00
[085h 0133 001h]              PCI Bus Number : 00

[086h 0134 002h]                    PCI Path : 1D,00


[088h 0136 001h]           Device Scope Type : 01 [PCI Endpoint Device]
[089h 0137 001h]                Entry Length : 08
[08Ah 0138 001h]                       Flags : 00
[08Bh 0139 001h]                    Reserved : 00
[08Ch 0140 001h]              Enumeration ID : 00
[08Dh 0141 001h]              PCI Bus Number : 00

[08Eh 0142 002h]                    PCI Path : 1D,01


[090h 0144 001h]           Device Scope Type : 01 [PCI Endpoint Device]
[091h 0145 001h]                Entry Length : 08
[092h 0146 001h]                       Flags : 00
[093h 0147 001h]                    Reserved : 00
[094h 0148 001h]              Enumeration ID : 00
[095h 0149 001h]              PCI Bus Number : 00

[096h 0150 002h]                    PCI Path : 1D,02


[098h 0152 001h]           Device Scope Type : 01 [PCI Endpoint Device]
[099h 0153 001h]                Entry Length : 08
[09Ah 0154 001h]                       Flags : 00
[09Bh 0155 001h]                    Reserved : 00
[09Ch 0156 001h]              Enumeration ID : 00
[09Dh 0157 001h]              PCI Bus Number : 00

[09Eh 0158 002h]                    PCI Path : 1D,07


[0A0h 0160 001h]           Device Scope Type : 01 [PCI Endpoint Device]
[0A1h 0161 001h]                Entry Length : 08
[0A2h 0162 001h]                       Flags : 00
[0A3h 0163 001h]                    Reserved : 00
[0A4h 0164 001h]              Enumeration ID : 00
[0A5h 0165 001h]              PCI Bus Number : 00

[0A6h 0166 002h]                    PCI Path : 1A,00


[0A8h 0168 001h]           Device Scope Type : 01 [PCI Endpoint Device]
[0A9h 0169 001h]                Entry Length : 08
[0AAh 0170 001h]                       Flags : 00
[0ABh 0171 001h]                    Reserved : 00
[0ACh 0172 001h]              Enumeration ID : 00
[0ADh 0173 001h]              PCI Bus Number : 00

[0AEh 0174 002h]                    PCI Path : 1A,01


[0B0h 0176 001h]           Device Scope Type : 01 [PCI Endpoint Device]
[0B1h 0177 001h]                Entry Length : 08
[0B2h 0178 001h]                       Flags : 00
[0B3h 0179 001h]                    Reserved : 00
[0B4h 0180 001h]              Enumeration ID : 00
[0B5h 0181 001h]              PCI Bus Number : 00

[0B6h 0182 002h]                    PCI Path : 1A,02


[0B8h 0184 001h]           Device Scope Type : 01 [PCI Endpoint Device]
[0B9h 0185 001h]                Entry Length : 08
[0BAh 0186 001h]                       Flags : 00
[0BBh 0187 001h]                    Reserved : 00
[0BCh 0188 001h]              Enumeration ID : 00
[0BDh 0189 001h]              PCI Bus Number : 00

[0BEh 0190 002h]                    PCI Path : 1A,07


[0C0h 0192 002h]               Subtable Type : 0002 [Root Port ATS Capability]
[0C2h 0194 002h]                      Length : 0018

[0C4h 0196 001h]                       Flags : 00
[0C5h 0197 001h]                    Reserved : 00
[0C6h 0198 002h]          PCI Segment Number : 0000

[0C8h 0200 001h]           Device Scope Type : 02 [PCI Bridge Device]
[0C9h 0201 001h]                Entry Length : 08
[0CAh 0202 001h]                       Flags : 00
[0CBh 0203 001h]                    Reserved : 00
[0CCh 0204 001h]              Enumeration ID : 00
[0CDh 0205 001h]              PCI Bus Number : 00

[0CEh 0206 002h]                    PCI Path : 03,00


[0D0h 0208 001h]           Device Scope Type : 02 [PCI Bridge Device]
[0D1h 0209 001h]                Entry Length : 08
[0D2h 0210 001h]                       Flags : 00
[0D3h 0211 001h]                    Reserved : 00
[0D4h 0212 001h]              Enumeration ID : 00
[0D5h 0213 001h]              PCI Bus Number : 00

[0D6h 0214 002h]                    PCI Path : 07,00


[0D8h 0216 002h]               Subtable Type : 0002 [Root Port ATS Capability]
[0DAh 0218 002h]                      Length : 0020

[0DCh 0220 001h]                       Flags : 00
[0DDh 0221 001h]                    Reserved : 00
[0DEh 0222 002h]          PCI Segment Number : 0000

[0E0h 0224 001h]           Device Scope Type : 02 [PCI Bridge Device]
[0E1h 0225 001h]                Entry Length : 08
[0E2h 0226 001h]                       Flags : 00
[0E3h 0227 001h]                    Reserved : 00
[0E4h 0228 001h]              Enumeration ID : 00
[0E5h 0229 001h]              PCI Bus Number : 20

[0E6h 0230 002h]                    PCI Path : 03,00


[0E8h 0232 001h]           Device Scope Type : 02 [PCI Bridge Device]
[0E9h 0233 001h]                Entry Length : 08
[0EAh 0234 001h]                       Flags : 00
[0EBh 0235 001h]                    Reserved : 00
[0ECh 0236 001h]              Enumeration ID : 00
[0EDh 0237 001h]              PCI Bus Number : 20

[0EEh 0238 002h]                    PCI Path : 07,00


[0F0h 0240 001h]           Device Scope Type : 02 [PCI Bridge Device]
[0F1h 0241 001h]                Entry Length : 08
[0F2h 0242 001h]                       Flags : 00
[0F3h 0243 001h]                    Reserved : 00
[0F4h 0244 001h]              Enumeration ID : 00
[0F5h 0245 001h]              PCI Bus Number : 20

[0F6h 0246 002h]                    PCI Path : 09,00


Raw Table Data: Length 248 (0xF8)

    0000: 44 4D 41 52 F8 00 00 00 01 BA 44 45 4C 4C 20 20  // DMAR......DELL  
    0010: 42 31 30 4B 20 20 20 00 15 00 00 00 41 53 4C 20  // B10K   .....ASL 
    0020: 61 00 00 00 27 00 00 00 00 00 00 00 00 00 00 00  // a...'...........
    0030: 00 00 28 00 00 00 00 00 00 E0 FF DF 00 00 00 00  // ..(.............
    0040: 02 08 00 00 00 20 03 00 02 08 00 00 00 20 07 00  // ..... ....... ..
    0050: 02 08 00 00 00 20 09 00 00 00 10 00 01 00 00 00  // ..... ..........
    0060: 00 00 DC FE 00 00 00 00 01 00 58 00 00 00 00 00  // ..........X.....
    0070: 00 80 E5 DB 00 00 00 00 FF FF E6 DB 00 00 00 00  // ................
    0080: 01 08 00 00 00 00 1D 00 01 08 00 00 00 00 1D 01  // ................
    0090: 01 08 00 00 00 00 1D 02 01 08 00 00 00 00 1D 07  // ................
    00A0: 01 08 00 00 00 00 1A 00 01 08 00 00 00 00 1A 01  // ................
    00B0: 01 08 00 00 00 00 1A 02 01 08 00 00 00 00 1A 07  // ................
    00C0: 02 00 18 00 00 00 00 00 02 08 00 00 00 00 03 00  // ................
    00D0: 02 08 00 00 00 00 07 00 02 00 20 00 00 00 00 00  // .......... .....
    00E0: 02 08 00 00 00 20 03 00 02 08 00 00 00 20 07 00  // ..... ....... ..
    00F0: 02 08 00 00 00 20 09 00                          // ..... ..
