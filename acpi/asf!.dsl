/*
 * Intel ACPI Component Architecture
 * AML/ASL+ Disassembler version 20260408 (32-bit version)
 * Copyright (c) 2000 - 2026 Intel Corporation
 * 
 * Disassembly of I:/ACPI/asf!.dat
 *
 * ACPI Data Table [ASF!]
 *
 * Format: [HexOffset DecimalOffset ByteLength]  FieldName : FieldValue (in hex)
 */

[000h 0000 004h]                   Signature : "ASF!"    [Alert Standard Format Table]
[004h 0004 004h]                Table Length : 00000096
[008h 0008 001h]                    Revision : 20
[009h 0009 001h]                    Checksum : 85
[00Ah 0010 006h]                      Oem ID : "DELL  "
[010h 0016 008h]                Oem Table ID : "B10K   "
[018h 0024 004h]                Oem Revision : 00000015
[01Ch 0028 004h]             Asl Compiler ID : "ASL "
[020h 0032 004h]       Asl Compiler Revision : 00000061

[024h 0036 001h]               Subtable Type : 04 [ASF Address]
[025h 0037 001h]                    Reserved : 00
[026h 0038 002h]                      Length : 0007
[028h 0040 001h]               Eprom Address : 00
[029h 0041 001h]                Device Count : 01
[02Ah 0042 001h]                   Addresses : 88 

[02Bh 0043 001h]               Subtable Type : 01 [ASF Alerts]
[02Ch 0044 001h]                    Reserved : 00
[02Dh 0045 002h]                      Length : 002C
[02Fh 0047 001h]                  AssertMask : 00
[030h 0048 001h]                DeassertMask : 00
[031h 0049 001h]                 Alert Count : 03
[032h 0050 001h]           Alert Data Length : 0C

[033h 0051 001h]                     Address : 89
[034h 0052 001h]                     Command : 04
[035h 0053 001h]                        Mask : 01
[036h 0054 001h]                       Value : 01
[037h 0055 001h]                  SensorType : 05
[038h 0056 001h]                        Type : 6F
[039h 0057 001h]                      Offset : 00
[03Ah 0058 001h]                  SourceType : 68
[03Bh 0059 001h]                    Severity : 08
[03Ch 0060 001h]                SensorNumber : 88
[03Dh 0061 001h]                      Entity : 17
[03Eh 0062 001h]                    Instance : 00

[03Fh 0063 001h]                     Address : 89
[040h 0064 001h]                     Command : 04
[041h 0065 001h]                        Mask : 04
[042h 0066 001h]                       Value : 04
[043h 0067 001h]                  SensorType : 07
[044h 0068 001h]                        Type : 6F
[045h 0069 001h]                      Offset : 00
[046h 0070 001h]                  SourceType : 68
[047h 0071 001h]                    Severity : 20
[048h 0072 001h]                SensorNumber : 88
[049h 0073 001h]                      Entity : 03
[04Ah 0074 001h]                    Instance : 00

[04Bh 0075 001h]                     Address : 89
[04Ch 0076 001h]                     Command : 05
[04Dh 0077 001h]                        Mask : 01
[04Eh 0078 001h]                       Value : 01
[04Fh 0079 001h]                  SensorType : 19
[050h 0080 001h]                        Type : 6F
[051h 0081 001h]                      Offset : 00
[052h 0082 001h]                  SourceType : 68
[053h 0083 001h]                    Severity : 20
[054h 0084 001h]                SensorNumber : 88
[055h 0085 001h]                      Entity : 22
[056h 0086 001h]                    Instance : 00

[057h 0087 001h]               Subtable Type : 02 [ASF Remote Control]
[058h 0088 001h]                    Reserved : 00
[059h 0089 002h]                      Length : 0018
[05Bh 0091 001h]               Control Count : 04
[05Ch 0092 001h]         Control Data Length : 04
[05Dh 0093 002h]                    Reserved : 0000

[05Fh 0095 001h]                    Function : 02
[060h 0096 001h]                     Address : 88
[061h 0097 001h]                     Command : 00
[062h 0098 001h]                       Value : 01

[063h 0099 001h]                    Function : 01
[064h 0100 001h]                     Address : 88
[065h 0101 001h]                     Command : 00
[066h 0102 001h]                       Value : 02

[067h 0103 001h]                    Function : 00
[068h 0104 001h]                     Address : 88
[069h 0105 001h]                     Command : 00
[06Ah 0106 001h]                       Value : 03

[06Bh 0107 001h]                    Function : 03
[06Ch 0108 001h]                     Address : 88
[06Dh 0109 001h]                     Command : 00
[06Eh 0110 001h]                       Value : 04

[06Fh 0111 001h]               Subtable Type : 03 [ASF RMCP Boot Options]
[070h 0112 001h]                    Reserved : 00
[071h 0113 002h]                      Length : 0017
[073h 0115 007h]                Capabilities : 22 18 00 00 00 03 0F
[07Ah 0122 001h]             Completion Code : 01
[07Bh 0123 004h]               Enterprise ID : 00000000
[07Fh 0127 001h]                     Command : 00
[080h 0128 002h]                   Parameter : 0000
[082h 0130 002h]                Boot Options : 0000
[084h 0132 002h]              Oem Parameters : 0000

[086h 0134 001h]               Subtable Type : 80 [ASF Information]
[087h 0135 001h]                    Reserved : 00
[088h 0136 002h]                      Length : 0010
[08Ah 0138 001h]         Minimum Reset Value : FF
[08Bh 0139 001h]    Minimum Polling Interval : 00
[08Ch 0140 002h]                   System ID : 026D
[08Eh 0142 004h]             Manufacturer ID : A2020000
[092h 0146 001h]                       Flags : 00
[093h 0147 003h]                    Reserved : 000000


Raw Table Data: Length 150 (0x96)

    0000: 41 53 46 21 96 00 00 00 20 85 44 45 4C 4C 20 20  // ASF!.... .DELL  
    0010: 42 31 30 4B 20 20 20 00 15 00 00 00 41 53 4C 20  // B10K   .....ASL 
    0020: 61 00 00 00 04 00 07 00 00 01 88 01 00 2C 00 00  // a............,..
    0030: 00 03 0C 89 04 01 01 05 6F 00 68 08 88 17 00 89  // ........o.h.....
    0040: 04 04 04 07 6F 00 68 20 88 03 00 89 05 01 01 19  // ....o.h ........
    0050: 6F 00 68 20 88 22 00 02 00 18 00 04 04 00 00 02  // o.h ."..........
    0060: 88 00 01 01 88 00 02 00 88 00 03 03 88 00 04 03  // ................
    0070: 00 17 00 22 18 00 00 00 03 0F 01 00 00 00 00 00  // ..."............
    0080: 00 00 00 00 00 00 80 00 10 00 FF 00 6D 02 00 00  // ............m...
    0090: 02 A2 00 00 00 00                                // ......
