/*
 * Intel ACPI Component Architecture
 * AML/ASL+ Disassembler version 20260408 (32-bit version)
 * Copyright (c) 2000 - 2026 Intel Corporation
 * 
 * Disassembling to symbolic ASL+ operators
 *
 * Disassembly of I:/ACPI/dsdt.dat
 *
 * Original Table Header:
 *     Signature        "DSDT"
 *     Length           0x00005908 (22792)
 *     Revision         0x01 **** 32-bit table (V1), no 64-bit math support
 *     Checksum         0xAE
 *     OEM ID           "DELL"
 *     OEM Table ID     "dt_ex"
 *     OEM Revision     0x00001000 (4096)
 *     Compiler ID      "INTL"
 *     Compiler Version 0x20050624 (537200164)
 */
DefinitionBlock ("", "DSDT", 1, "DELL", "dt_ex", 0x00001000)
{
    Method (DBIN, 0, NotSerialized)
    {
        Noop
    }

    Scope (\)
    {
        Device (_SB.VBTN)
        {
            Name (_HID, EisaId ("PNP0C0C") /* Power Button Device */)  // _HID: Hardware ID
            Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
            {
                One, 
                0x04
            })
        }

        OperationRegion (SSTS, SystemIO, 0x0828, One)
        Field (SSTS, ByteAcc, NoLock, WriteAsZeros)
        {
            TSTS,   1
        }

        OperationRegion (SACT, SystemIO, 0x082A, One)
        Field (SACT, ByteAcc, NoLock, WriteAsZeros)
        {
                ,   2, 
            TPOL,   1
        }
    }

    Scope (_GPE)
    {
        Method (_L00, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            TPOL = Zero
            TSTS = One
            Notify (\_SB.VBTN, 0x02) // Device Wake
        }
    }

    Scope (_SB)
    {
        Method (_INI, 0, NotSerialized)  // _INI: Initialize
        {
            If (CondRefOf (_OSI, Local0))
            {
                If (_OSI ("Windows 2001"))
                {
                    MSOS = 0x04
                }
            }
        }
    }

    Scope (\)
    {
        Name (MSOS, Zero)
        Mutex (MTX, 0x01)
        Method (CMRD, 1, NotSerialized)
        {
            Acquire (SMIM, 0xFFFF)
            Local0 = Arg0
            Local0 &= 0x7F
            SMID = Local0
            SMIC = 0x84
            SMIC = 0x85
            Local0 = SMID /* \SMID */
            Release (SMIM)
            Return (Local0)
        }

        Method (CMWR, 2, NotSerialized)
        {
            Acquire (SMIM, 0xFFFF)
            Local0 = Arg0
            Local0 |= 0x80
            SMID = Local0
            SMIC = 0x84
            SMID = Arg1
            SMIC = 0x85
            Release (SMIM)
        }

        Method (GCKB, 0, NotSerialized)
        {
            Return ((0x20 & CMRD (0x26)))
        }

        Method (GCMS, 0, NotSerialized)
        {
            Return ((0x40 & CMRD (0x6F)))
        }

        Method (GCON, 0, NotSerialized)
        {
            Return ((0x04 & CMRD (0x55)))
        }

        Method (GCUC, 0, NotSerialized)
        {
            Local0 = (One & CMRD (0x22))
            Return ((One ^ Local0))
        }

        Method (GCS1, 0, NotSerialized)
        {
            Return ((0x03 & CMRD (0x25)))
        }

        Method (GCS2, 0, NotSerialized)
        {
            Return ((0x0C & CMRD (0x25)))
        }

        Method (GCFD, 0, NotSerialized)
        {
            Return ((0x18 & CMRD (0x55)))
        }

        Method (GCPP, 0, NotSerialized)
        {
            Return ((0x70 & CMRD (0x23)))
        }

        Method (GCTP, 0, NotSerialized)
        {
            Return ((0x40 & CMRD (0x22)))
        }

        Method (GCNC, 0, NotSerialized)
        {
            Return ((0x03 & CMRD (0x59)))
        }

        Method (HACK, 0, NotSerialized)
        {
            If ((MSOS == 0x04))
            {
                Local0 = CMRD (0x6F)
                Local0 |= 0x04
                CMWR (0x6F, Local0)
                Return (One)
            }
            Else
            {
                Local0 = CMRD (0x6F)
                Local0 &= 0xFB
                CMWR (0x6F, Local0)
            }

            Local0 = (SizeOf (_OS) + One)
            Local1 = Local0
            Name (BUF0, Buffer (Local0){})
            Name (BUF1, Buffer (Local0){})
            Name (OSNT, One)
            Name (OS98, One)
            BUF0 = _OS /* \_OS_ */
            BUF1 = "Microsoft Windows NT"
            While (Local0)
            {
                Local0--
                If ((DerefOf (BUF0 [Local0]) == DerefOf (BUF1 [Local0]))){}
                Else
                {
                    OSNT = Zero
                }
            }

            If (OSNT)
            {
                MSOS = 0x03
                Return (One)
            }
            Else
            {
                BUF1 = "Microsoft Windows"
                While (Local1)
                {
                    Local1--
                    If ((DerefOf (BUF0 [Local1]) == DerefOf (BUF1 [Local1]))){}
                    Else
                    {
                        OS98 = Zero
                    }
                }

                If (OS98)
                {
                    MSOS = One
                    Return (Zero)
                }
                Else
                {
                    MSOS = 0x02
                    Return (Zero)
                }
            }
        }

        Method (ISLI, 0, NotSerialized)
        {
            If (CondRefOf (_OSI, Local0))
            {
                If (_OSI ("Linux"))
                {
                    Return (One)
                }
                Else
                {
                    Return (Zero)
                }
            }
            Else
            {
                Return (Zero)
            }
        }
    }

    Scope (_SB)
    {
    }

    OperationRegion (CMS, SystemIO, 0x70, 0x02)
    Field (CMS, ByteAcc, NoLock, Preserve)
    {
        CMSI,   8, 
        CMSD,   8
    }

    OperationRegion (SMIR, SystemIO, 0xB2, 0x02)
    Field (SMIR, ByteAcc, NoLock, Preserve)
    {
        SMIC,   8, 
        SMID,   8
    }

    OperationRegion (STON, SystemIO, 0x84, One)
    Field (STON, ByteAcc, NoLock, Preserve)
    {
        MGIC,   8
    }

    OperationRegion (SIO, SystemIO, 0x2E, 0x02)
    Field (SIO, ByteAcc, NoLock, Preserve)
    {
        SIOI,   8, 
        SIOD,   8
    }

    OperationRegion (PM1R, SystemIO, 0x0800, 0x04)
    Field (PM1R, ByteAcc, NoLock, Preserve)
    {
        PMS1,   8, 
        PMS2,   8, 
        PME1,   8, 
        PME2,   8
    }

    OperationRegion (GPST, SystemIO, 0x0820, One)
    Field (GPST, ByteAcc, NoLock, Preserve)
    {
        GST0,   8
    }

    OperationRegion (GLBC, SystemIO, 0x0828, 0x06)
    Field (GLBC, ByteAcc, NoLock, Preserve)
    {
        THRP,   8, 
        GLBT,   8, 
        EOS,    8, 
        LIDP,   8, 
        THME,   8, 
        RIEN,   8
    }

    OperationRegion (GPEC, SystemIO, 0x0842, One)
    Field (GPEC, ByteAcc, NoLock, Preserve)
    {
        THPL,   1, 
        SWGP,   1, 
        Offset (0x01)
    }

    OperationRegion (PMES, SystemIO, 0x0C00, One)
    Field (PMES, ByteAcc, NoLock, Preserve)
    {
        GSTS,   8
    }

    Mutex (SMIM, 0x01)
    Mutex (SMIX, 0x01)
    Name (SXX0, Buffer (0x0100){})
    Name (SXX1, Buffer (0x08){})
    CreateWordField (SXX1, Zero, SXX2)
    CreateWordField (SXX1, 0x04, SXX3)
    Method (SMI, 2, NotSerialized)
    {
        Acquire (SMIM, 0xFFFF)
        SMID = Arg1
        SMIC = Arg0
        Local0 = MGIC /* \MGIC */
        Local1 = SMID /* \SMID */
        Release (SMIM)
        Return (Local1)
    }

    Method (SMI1, 1, NotSerialized)
    {
        Acquire (SMIM, 0xFFFF)
        SMIC = Arg0
        Local0 = MGIC /* \MGIC */
        Local0 = SMID /* \SMID */
        Release (SMIM)
        Return (Local0)
    }

    Method (SMI2, 1, NotSerialized)
    {
        Acquire (SMIM, 0xFFFF)
        SMIC = Arg0
        Local0 = MGIC /* \MGIC */
        Local1 = SMIC /* \SMIC */
        Local0 = SMID /* \SMID */
        Local0 <<= 0x08
        Local0 += Local1
        Release (SMIM)
        Return (Local0)
    }

    Method (SMI4, 1, NotSerialized)
    {
        Local0 = (Arg0 + One)
        Local2 = SMI2 (Arg0)
        Local1 = SMI2 (Local0)
        Local1 <<= 0x10
        Local0 = (Local1 + Local2)
        Return (Local0)
    }

    Method (GTMR, 0, NotSerialized)
    {
        Return (SMI4 (0x78))
    }

    Method (GTML, 0, NotSerialized)
    {
        Return (SMI4 (0x74))
    }

    Method (GTMH, 0, NotSerialized)
    {
        Return (SMI4 (0x76))
    }

    Method (GTOM, 0, NotSerialized)
    {
        Return (SMI4 (0x81))
    }

    Method (GUSB, 0, NotSerialized)
    {
        If (ISLI ())
        {
            Return (Zero)
        }
        Else
        {
            Return (SMI2 (0xBA))
        }
    }

    Method (GTPM, 0, NotSerialized)
    {
        Return (SMI (0x9B, Zero))
    }

    Method (SX10, 0, NotSerialized)
    {
        Acquire (SMIX, 0xFFFF)
        SXX2 = Zero
    }

    Method (SX30, 1, NotSerialized)
    {
        Local0 = SXX2 /* \SXX2 */
        Local0++
        If ((Local0 <= SizeOf (SXX0)))
        {
            CreateByteField (SXX0, SXX2, SX20)
            SX20 = Arg0
            SXX2 = Local0
        }
    }

    Method (SX33, 2, NotSerialized)
    {
        If ((Arg1 < SizeOf (Arg0)))
        {
            CreateByteField (Arg0, Arg1, SX20)
            SX30 (SX20)
        }
    }

    Method (SX34, 2, NotSerialized)
    {
        Local0 = Zero
        While ((Local0 < Arg1))
        {
            SX33 (Arg0, Local0)
            Local0++
        }
    }

    Method (SXX6, 2, NotSerialized)
    {
        SMID = Arg1
        SMIC = Arg0
        Local0 = SMIC /* \SMIC */
        While ((Local0 != Zero))
        {
            Local0 = SMIC /* \SMIC */
        }

        Return (SMID) /* \SMID */
    }

    Method (SXX5, 2, NotSerialized)
    {
        If ((Arg1 < SizeOf (Arg0)))
        {
            CreateByteField (Arg0, Arg1, SX20)
            SXX6 (0x98, SX20)
        }
    }

    Method (SXX4, 0, NotSerialized)
    {
        SXX6 (0x96, Zero)
        Local0 = Zero
        While ((Local0 < SXX2))
        {
            SXX5 (SXX0, Local0)
            Local0++
        }
    }

    Method (SXX8, 2, NotSerialized)
    {
        If ((Arg1 < SizeOf (Arg0)))
        {
            CreateByteField (Arg0, Arg1, SX20)
            SX20 = SXX6 (0x97, Zero)
        }
    }

    Method (SXX7, 0, NotSerialized)
    {
        Local0 = Zero
        While ((Local0 < SXX3))
        {
            Local1 = (SXX2 + Local0)
            SXX8 (SXX0, Local1)
            Local0++
        }
    }

    Method (SX11, 0, NotSerialized)
    {
        SXX4 ()
        SXX3 = SXX6 (0x99, Zero)
        Local0 = (SXX2 + SXX3) /* \SXX3 */
        If ((SizeOf (SXX0) < Local0))
        {
            Local0 = SizeOf (SXX0)
            Local0 -= SXX2 /* \SXX2 */
            SXX3 = Local0
        }

        SXX7 ()
    }

    Method (SX40, 0, NotSerialized)
    {
        Local0 = SXX2 /* \SXX2 */
        Local0++
        If ((Local0 <= SizeOf (SXX0)))
        {
            CreateByteField (SXX0, SXX2, SX20)
            SXX2 = Local0
            Return (SX20) /* \SX40.SX20 */
        }

        Return (Zero)
    }

    Method (SX41, 0, NotSerialized)
    {
        Local0 = SXX2 /* \SXX2 */
        Local0 += 0x02
        If ((Local0 <= SizeOf (SXX0)))
        {
            CreateWordField (SXX0, SXX2, SX21)
            SXX2 = Local0
            Return (SX21) /* \SX41.SX21 */
        }

        Return (Zero)
    }

    Method (SX42, 0, NotSerialized)
    {
        Local0 = SXX2 /* \SXX2 */
        Local0 += 0x04
        If ((Local0 <= SizeOf (SXX0)))
        {
            CreateDWordField (SXX0, SXX2, SX22)
            SXX2 = Local0
            Return (SX22) /* \SX42.SX22 */
        }

        Return (Zero)
    }

    Method (SX43, 2, NotSerialized)
    {
        If ((Arg1 < SizeOf (Arg0)))
        {
            CreateByteField (Arg0, Arg1, SX20)
            SX20 = SX40 ()
        }
    }

    Method (SX44, 2, NotSerialized)
    {
        Local0 = Zero
        While ((Local0 < Arg1))
        {
            SX43 (Arg0, Local0)
            Local0++
        }
    }

    Method (SX12, 0, NotSerialized)
    {
        Release (SMIX)
    }

    Method (GMI0, 0, NotSerialized)
    {
        Local0 = SMI2 (0xD4)
        Local0 <<= 0x10
        Return (Local0)
    }

    Method (GMX0, 0, NotSerialized)
    {
        Local0 = SMI2 (0xD5)
        Local0 <<= 0x10
        If ((Local0 != Zero))
        {
            Local0 |= 0xFFFF
        }

        Return (Local0)
    }

    Method (GMI1, 0, NotSerialized)
    {
        Local0 = SMI2 (0xD0)
        Local0 <<= 0x10
        Return (Local0)
    }

    Method (GMX1, 0, NotSerialized)
    {
        Local0 = SMI2 (0xD1)
        Local0 <<= 0x10
        If ((Local0 != Zero))
        {
            Local0 |= 0xFFFF
        }

        Return (Local0)
    }

    Method (GIB0, 0, NotSerialized)
    {
        Local0 = SMI2 (0xD6)
        Local0 &= 0xFFFF
        Return (Local0)
    }

    Method (GIX0, 0, NotSerialized)
    {
        Local0 = SMI2 (0xD7)
        Local0 &= 0xFFFF
        Return (Local0)
    }

    Method (GIB1, 0, NotSerialized)
    {
        Local0 = SMI2 (0xD2)
        Local0 &= 0xFFFF
        Return (Local0)
    }

    Method (GIX1, 0, NotSerialized)
    {
        Local0 = SMI2 (0xD3)
        Local0 &= 0xFFFF
        Return (Local0)
    }

    Scope (_SB)
    {
        Device (AMW0)
        {
            Mutex (WMIX, 0x01)
            Name (_HID, "*pnp0c14")  // _HID: Hardware ID
            Name (_UID, Zero)  // _UID: Unique ID
            Method (STBY, 3, NotSerialized)
            {
                CreateByteField (Arg0, Arg1, TMP)
                TMP = Arg2
            }

            Method (STWD, 3, NotSerialized)
            {
                CreateWordField (Arg0, Arg1, TMP)
                TMP = Arg2
            }

            Method (STDW, 3, NotSerialized)
            {
                CreateDWordField (Arg0, Arg1, TMP)
                TMP = Arg2
            }

            Method (CLBY, 1, NotSerialized)
            {
                Local0 = Zero
                While ((Local0 < SizeOf (Arg0)))
                {
                    STBY (Arg0, Local0, Zero)
                    Local0++
                }
            }

            Name (_WDG, Buffer (0x64)
            {
                /* 0000 */  0xBC, 0xDC, 0x9D, 0x8D, 0x97, 0xA9, 0xDA, 0x11,  // ........
                /* 0008 */  0xB0, 0x12, 0xB6, 0x22, 0xA1, 0xEF, 0x54, 0x92,  // ..."..T.
                /* 0010 */  0x41, 0x41, 0x01, 0x00, 0xCE, 0x93, 0x05, 0xA8,  // AA......
                /* 0018 */  0x97, 0xA9, 0xDA, 0x11, 0xB0, 0x12, 0xB6, 0x22,  // ......."
                /* 0020 */  0xA1, 0xEF, 0x54, 0x92, 0x42, 0x41, 0x01, 0x02,  // ..T.BA..
                /* 0028 */  0x94, 0x59, 0xBB, 0x9D, 0x97, 0xA9, 0xDA, 0x11,  // .Y......
                /* 0030 */  0xB0, 0x12, 0xB6, 0x22, 0xA1, 0xEF, 0x54, 0x92,  // ..."..T.
                /* 0038 */  0xD0, 0x00, 0x01, 0x08, 0xE0, 0x6C, 0x77, 0xA3,  // .....lw.
                /* 0040 */  0x88, 0x1E, 0xDB, 0x11, 0xA9, 0x8B, 0x08, 0x00,  // ........
                /* 0048 */  0x20, 0x0C, 0x9A, 0x66, 0x42, 0x43, 0x01, 0x00,  //  ..fBC..
                /* 0050 */  0x21, 0x12, 0x90, 0x05, 0x66, 0xD5, 0xD1, 0x11,  // !...f...
                /* 0058 */  0xB2, 0xF0, 0x00, 0xA0, 0xC9, 0x06, 0x29, 0x10,  // ......).
                /* 0060 */  0x4D, 0x4F, 0x01, 0x00                           // MO..
            })
            Name (INFO, Buffer (0x80){})
            Name (ECD0, Zero)
            Method (WED0, 1, NotSerialized)
            {
                ECD0 = Arg0
                Return (Zero)
            }

            Method (WCAA, 1, NotSerialized)
            {
                Return (Zero)
            }

            Method (WQAA, 1, NotSerialized)
            {
                Acquire (WMIX, 0xFFFF)
                CLBY (INFO)
                If ((Arg0 != Zero))
                {
                    Local1 = INFO /* \_SB_.AMW0.INFO */
                }
                Else
                {
                    STDW (INFO, Zero, 0x4C4C4544)
                    STDW (INFO, 0x04, 0x494D5720)
                    STDW (INFO, 0x08, One)
                    STDW (INFO, 0x0C, 0x1000)
                    Local1 = INFO /* \_SB_.AMW0.INFO */
                }

                Release (WMIX)
                Return (Local1)
            }

            Method (WSAA, 2, NotSerialized)
            {
                Return (Arg1)
            }

            Method (WMBA, 3, NotSerialized)
            {
                CreateDWordField (Arg2, 0x28, WBUF)
                Local1 = (WBUF + 0x2C)
                If ((Local1 <= 0x1000))
                {
                    Local0 = WMI (Arg2, Local1)
                }

                Return (Local0)
            }

            Name (WMI2, Buffer (0x80){})
            Name (WMI3, Zero)
            Method (WMI6, 0, NotSerialized)
            {
                Acquire (WMIX, 0xFFFF)
                WMI3 = Zero
                CLBY (WMI2)
            }

            Method (WMI7, 0, NotSerialized)
            {
                Acquire (WMIX, 0xFFFF)
                WMI3 = Zero
            }

            Method (WMI8, 1, NotSerialized)
            {
                Local0 = WMI3 /* \_SB_.AMW0.WMI3 */
                Local0 += 0x02
                If ((Local0 <= SizeOf (WMI2)))
                {
                    CreateWordField (WMI2, WMI3, WMI9)
                    WMI9 = Arg0
                    WMI3 = Local0
                }
            }

            Method (_WED, 1, NotSerialized)  // _Wxx: Wake Event, xx=0x00-0xFF
            {
                WMI6 ()
                If (((Arg0 != 0xD0) || (ECD0 == Zero)))
                {
                    WMI7 ()
                    Return (WMI2) /* \_SB_.AMW0.WMI2 */
                }
                Else
                {
                    SX10 ()
                    SX30 (One)
                    SX11 ()
                    Local0 = SX41 ()
                    While ((Local0 > Zero))
                    {
                        WMI8 (Local0)
                        While ((Local0 > Zero))
                        {
                            WMI8 (SX41 ())
                            Local0 -= One
                        }

                        Local0 = SX41 ()
                    }

                    WMI8 (Zero)
                    SX12 ()
                }

                WMI7 ()
                Return (WMI2) /* \_SB_.AMW0.WMI2 */
            }

            Name (WQMO, Buffer (0x056F)
            {
                /* 0000 */  0x46, 0x4F, 0x4D, 0x42, 0x01, 0x00, 0x00, 0x00,  // FOMB....
                /* 0008 */  0x5F, 0x05, 0x00, 0x00, 0x88, 0x1C, 0x00, 0x00,  // _.......
                /* 0010 */  0x44, 0x53, 0x00, 0x01, 0x1A, 0x7D, 0xDA, 0x54,  // DS...}.T
                /* 0018 */  0x18, 0xD5, 0x8D, 0x00, 0x01, 0x06, 0x18, 0x42,  // .......B
                /* 0020 */  0x10, 0x0F, 0x10, 0x22, 0x21, 0x04, 0x12, 0x01,  // ..."!...
                /* 0028 */  0xA1, 0xC8, 0x2C, 0x0C, 0x86, 0x10, 0x38, 0x2E,  // ..,...8.
                /* 0030 */  0x84, 0x1C, 0x40, 0x48, 0x1C, 0x14, 0x4A, 0x08,  // ..@H..J.
                /* 0038 */  0x84, 0xFA, 0x13, 0xC8, 0xAF, 0x00, 0x84, 0x0E,  // ........
                /* 0040 */  0x05, 0xC8, 0x14, 0x60, 0x50, 0x80, 0x53, 0x04,  // ...`P.S.
                /* 0048 */  0x11, 0xF4, 0x2A, 0xC0, 0xA6, 0x00, 0x93, 0x02,  // ..*.....
                /* 0050 */  0x2C, 0x0A, 0xD0, 0x2E, 0xC0, 0xB2, 0x00, 0xDD,  // ,.......
                /* 0058 */  0x02, 0xA4, 0xC3, 0x12, 0x91, 0xE0, 0x28, 0x31,  // ......(1
                /* 0060 */  0xE0, 0x28, 0x9D, 0xD8, 0xC2, 0x0D, 0x1B, 0xBC,  // .(......
                /* 0068 */  0x50, 0x14, 0xCD, 0x20, 0x4A, 0x82, 0xCA, 0x05,  // P.. J...
                /* 0070 */  0xF8, 0x46, 0x10, 0x78, 0xB9, 0x02, 0x24, 0x4F,  // .F.x..$O
                /* 0078 */  0x40, 0x9A, 0x05, 0x18, 0x16, 0x60, 0x5D, 0x80,  // @....`].
                /* 0080 */  0xEC, 0x21, 0x50, 0xA9, 0x43, 0x40, 0xC9, 0x19,  // .!P.C@..
                /* 0088 */  0x02, 0x6A, 0x00, 0xAD, 0x4E, 0x40, 0xF8, 0x95,  // .j..N@..
                /* 0090 */  0x4E, 0x09, 0x49, 0x10, 0xCE, 0x58, 0xC5, 0xE3,  // N.I..X..
                /* 0098 */  0x6B, 0x16, 0x4D, 0xCF, 0x49, 0xCE, 0x31, 0xE4,  // k.M.I.1.
                /* 00A0 */  0x78, 0x5C, 0xE8, 0x41, 0xF0, 0x40, 0x0A, 0x40,  // x\.A.@.@
                /* 00A8 */  0x58, 0x78, 0x08, 0x45, 0x80, 0x41, 0x49, 0x18,  // Xx.E.AI.
                /* 00B0 */  0x0B, 0x75, 0x31, 0x6A, 0xD4, 0x48, 0xD9, 0x80,  // .u1j.H..
                /* 00B8 */  0x0C, 0x51, 0xDA, 0xA8, 0xD1, 0x03, 0x3A, 0xBF,  // .Q....:.
                /* 00C0 */  0x23, 0x39, 0xBB, 0xA3, 0x3B, 0x92, 0x04, 0x46,  // #9..;..F
                /* 00C8 */  0x3D, 0xA6, 0x63, 0x2C, 0x6C, 0x46, 0x42, 0x8D,  // =.c,lFB.
                /* 00D0 */  0xD1, 0x1C, 0x14, 0x81, 0xC6, 0x0D, 0xDA, 0x12,  // ........
                /* 00D8 */  0x61, 0x35, 0xAE, 0xD8, 0x67, 0x66, 0xE1, 0xC3,  // a5..gf..
                /* 00E0 */  0x12, 0xC6, 0x11, 0x1C, 0x58, 0x82, 0x46, 0xD1,  // ....X.F.
                /* 00E8 */  0x34, 0xC7, 0xB3, 0x0D, 0x91, 0xE0, 0x20, 0x42,  // 4..... B
                /* 00F0 */  0x63, 0x64, 0x40, 0xC8, 0xF3, 0xB0, 0x05, 0x7A,  // cd@....z
                /* 00F8 */  0xE4, 0x09, 0xEC, 0x1E, 0x51, 0x0A, 0x11, 0x34,  // ....Q..4
                /* 0100 */  0xDF, 0x13, 0xA9, 0x51, 0x80, 0x36, 0x0C, 0xD9,  // ...Q.6..
                /* 0108 */  0x3A, 0x1B, 0x68, 0xA8, 0xB1, 0x1A, 0x43, 0x11,  // :.h...C.
                /* 0110 */  0x44, 0x84, 0xA0, 0x51, 0x0C, 0x16, 0x21, 0x54,  // D..Q..!T
                /* 0118 */  0x88, 0xFF, 0x7F, 0x94, 0xA8, 0xA7, 0x14, 0x24,  // .......$
                /* 0120 */  0x6A, 0x65, 0x20, 0x42, 0x0B, 0x66, 0x04, 0x66,  // je B.f.f
                /* 0128 */  0x7F, 0x10, 0x24, 0xC6, 0x99, 0x41, 0x87, 0x05,  // ..$..A..
                /* 0130 */  0xCB, 0x00, 0x91, 0x11, 0x41, 0xA3, 0x61, 0x67,  // ....A.ag
                /* 0138 */  0x01, 0x0F, 0xC7, 0x33, 0x69, 0x7E, 0x62, 0x1A,  // ...3i~b.
                /* 0140 */  0x9C, 0x09, 0xC6, 0x86, 0x90, 0x06, 0x08, 0x89,  // ........
                /* 0148 */  0x3A, 0x38, 0x50, 0x02, 0x4B, 0x19, 0x38, 0xB1,  // :8P.K.8.
                /* 0150 */  0x3D, 0x2E, 0x8D, 0xEF, 0x8C, 0xA3, 0x86, 0x38,  // =......8
                /* 0158 */  0xF5, 0x33, 0xF3, 0x3F, 0xC2, 0x5B, 0xF0, 0x11,  // .3.?.[..
                /* 0160 */  0x80, 0x8F, 0xC1, 0x83, 0x3D, 0x84, 0x80, 0x47,  // ....=..G
                /* 0168 */  0xC8, 0xCE, 0x00, 0x06, 0xC4, 0x7B, 0x9F, 0x34,  // .....{.4
                /* 0170 */  0x99, 0x8B, 0xCF, 0x02, 0x30, 0x86, 0x0F, 0xD7,  // ....0...
                /* 0178 */  0xF8, 0x28, 0x34, 0x1E, 0x76, 0x3E, 0x60, 0xE3,  // .(4.v>`.
                /* 0180 */  0xE2, 0xF0, 0x3E, 0x14, 0x9C, 0x70, 0xB1, 0x20,  // ..>..p. 
                /* 0188 */  0x0A, 0x00, 0x21, 0x59, 0xE7, 0x03, 0xF4, 0xAC,  // ..!Y....
                /* 0190 */  0x8F, 0x2D, 0xE0, 0xC3, 0x40, 0xB3, 0x77, 0x08,  // .-..@.w.
                /* 0198 */  0x42, 0xF0, 0x22, 0xE0, 0xA3, 0x83, 0x8F, 0x1B,  // B.".....
                /* 01A0 */  0x1E, 0xF7, 0xF3, 0x06, 0x18, 0x0E, 0x07, 0x1E,  // ........
                /* 01A8 */  0x8E, 0x4F, 0x1B, 0xC0, 0x65, 0x04, 0x5C, 0xDA,  // .O..e.\.
                /* 01B0 */  0x93, 0xC2, 0x04, 0x92, 0xFC, 0x04, 0x90, 0x18,  // ........
                /* 01B8 */  0x18, 0xD4, 0x81, 0xC0, 0x07, 0x0B, 0xB8, 0x92,  // ........
                /* 01C0 */  0xE0, 0x50, 0xC3, 0xF3, 0xC4, 0x1E, 0x10, 0xFE,  // .P......
                /* 01C8 */  0xFF, 0x47, 0x79, 0x22, 0x2F, 0x06, 0x9E, 0xFE,  // .Gy"/...
                /* 01D0 */  0x63, 0x00, 0x8C, 0x03, 0x82, 0xA7, 0x75, 0x52,  // c.....uR
                /* 01D8 */  0xBE, 0x79, 0x3C, 0x48, 0x78, 0x50, 0x61, 0x12,  // .y<HxPa.
                /* 01E0 */  0xF8, 0x94, 0xC0, 0xD0, 0xF8, 0x71, 0x03, 0xAC,  // .....q..
                /* 01E8 */  0xA3, 0xC6, 0x1F, 0x10, 0xE0, 0x9D, 0x24, 0xCE,  // ......$.
                /* 01F0 */  0xAF, 0xCF, 0x01, 0xE8, 0xD0, 0x70, 0x8A, 0x0C,  // .....p..
                /* 01F8 */  0xE4, 0x35, 0xE0, 0xA4, 0x4F, 0xC9, 0xE3, 0x4B,  // .5..O..K
                /* 0200 */  0xE0, 0x33, 0x07, 0xEC, 0xBB, 0xC1, 0x61, 0x1C,  // .3....a.
                /* 0208 */  0x4C, 0x88, 0x08, 0xEF, 0x01, 0x4F, 0x1D, 0xBE,  // L....O..
                /* 0210 */  0x6B, 0x3C, 0x0A, 0x04, 0x8A, 0xD0, 0xDB, 0x99,  // k<......
                /* 0218 */  0x83, 0x9E, 0x42, 0x8C, 0x12, 0xED, 0xAC, 0xC2,  // ..B.....
                /* 0220 */  0x3C, 0x70, 0x44, 0xF1, 0x91, 0xC3, 0x08, 0xEF,  // <pD.....
                /* 0228 */  0x1E, 0xBE, 0x13, 0x3C, 0x80, 0xB4, 0x36, 0x39,  // ...<..69
                /* 0230 */  0xE1, 0x06, 0x7A, 0xE6, 0x60, 0xD1, 0xCE, 0x2C,  // ..z.`..,
                /* 0238 */  0xB2, 0x00, 0xA2, 0x48, 0xA3, 0x41, 0x9D, 0x11,  // ...H.A..
                /* 0240 */  0x7C, 0x1A, 0xF0, 0xB4, 0x9E, 0x62, 0x7C, 0x94,  // |....b|.
                /* 0248 */  0x30, 0xC8, 0x19, 0x1E, 0xD8, 0x73, 0xC2, 0x63,  // 0....s.c
                /* 0250 */  0x80, 0x07, 0xCC, 0xEE, 0x07, 0x3E, 0x4E, 0xF8,  // .....>N.
                /* 0258 */  0x5C, 0x80, 0x77, 0x0D, 0xA8, 0x19, 0xFA, 0xB0,  // \.w.....
                /* 0260 */  0x01, 0xE7, 0xD0, 0x81, 0x3F, 0x4D, 0xE0, 0x0F,  // ....?M..
                /* 0268 */  0x16, 0xF8, 0xF1, 0xF8, 0x9A, 0xC3, 0x26, 0x9C,  // ......&.
                /* 0270 */  0xC0, 0xF2, 0x07, 0x81, 0x1A, 0x99, 0xA1, 0x3D,  // .......=
                /* 0278 */  0xCB, 0xD3, 0x7A, 0x0D, 0xF0, 0x69, 0xC7, 0x04,  // ..z..i..
                /* 0280 */  0x3E, 0x6F, 0xF8, 0xFF, 0xFF, 0xCF, 0xF1, 0x78,  // >o.....x
                /* 0288 */  0xC0, 0xAF, 0xF8, 0x74, 0x41, 0xEE, 0x0A, 0x9E,  // ...tA...
                /* 0290 */  0xAF, 0xCF, 0x2E, 0xCC, 0xC6, 0x78, 0x50, 0xA3,  // .....xP.
                /* 0298 */  0xF0, 0x01, 0x07, 0x77, 0x76, 0xF1, 0x11, 0xC0,  // ...wv...
                /* 02A0 */  0x67, 0x17, 0xE0, 0x39, 0x89, 0x67, 0x09, 0xF0,  // g..9.g..
                /* 02A8 */  0x1E, 0x02, 0x7C, 0x22, 0x89, 0xF7, 0xB0, 0x05,  // ..|"....
                /* 02B0 */  0x63, 0xC4, 0x78, 0xC8, 0x33, 0xAE, 0x7A, 0x18,  // c.x.3.z.
                /* 02B8 */  0xBA, 0x08, 0x58, 0xDD, 0x7D, 0x05, 0x75, 0xF4,  // ..X.}.u.
                /* 02C0 */  0x02, 0x13, 0xD4, 0x6B, 0x06, 0xEE, 0xF4, 0x02,  // ...k....
                /* 02C8 */  0x7C, 0x4E, 0x59, 0xF0, 0xFE, 0xFF, 0xA7, 0x2C,  // |NY....,
                /* 02D0 */  0xE0, 0x7E, 0x55, 0xE0, 0x47, 0x14, 0x30, 0x40,  // .~U.G.0@
                /* 02D8 */  0x76, 0x76, 0x3A, 0x11, 0xC2, 0x7B, 0xC9, 0x73,  // vv:..{.s
                /* 02E0 */  0x88, 0x6F, 0x57, 0x3E, 0x98, 0x04, 0x79, 0x0E,  // .oW>..y.
                /* 02E8 */  0x88, 0xF0, 0x94, 0xC5, 0xEF, 0x03, 0x51, 0x62,  // ......Qb
                /* 02F0 */  0x1E, 0x50, 0xA4, 0x28, 0x46, 0x0C, 0xF2, 0x84,  // .P.(F...
                /* 02F8 */  0xE5, 0xEB, 0x49, 0x0C, 0x43, 0x07, 0x0B, 0x17,  // ..I.C...
                /* 0300 */  0x3E, 0xC2, 0x53, 0x16, 0x60, 0xF1, 0x92, 0x85,  // >.S.`...
                /* 0308 */  0x39, 0x65, 0xC1, 0x7C, 0x1B, 0xF8, 0x94, 0x05,  // 9e.|....
                /* 0310 */  0x8E, 0xFF, 0xFF, 0x29, 0x0B, 0x5C, 0xE3, 0x7E,  // ...).\.~
                /* 0318 */  0xCA, 0x02, 0x66, 0xD2, 0x9F, 0x02, 0x3E, 0xD5,  // ..f...>.
                /* 0320 */  0xF8, 0x09, 0xA0, 0xE8, 0x07, 0x0B, 0x0A, 0xE3,  // ........
                /* 0328 */  0x53, 0x16, 0xE0, 0x4A, 0xDE, 0x01, 0x01, 0x34,  // S..J...4
                /* 0330 */  0x67, 0x27, 0xDF, 0x16, 0x0C, 0x76, 0xCC, 0xBE,  // g'...v..
                /* 0338 */  0x64, 0xF8, 0x94, 0x08, 0x86, 0x43, 0x86, 0xEF,  // d....C..
                /* 0340 */  0x54, 0x87, 0xF2, 0xC8, 0xF1, 0x14, 0xE0, 0x23,  // T......#
                /* 0348 */  0x16, 0xD8, 0xE3, 0x1C, 0x03, 0x74, 0x5C, 0xF1,  // .....t\.
                /* 0350 */  0x11, 0xCB, 0xFF, 0xFF, 0x23, 0x16, 0xC0, 0x8D,  // ....#...
                /* 0358 */  0x03, 0x08, 0xFE, 0xD4, 0x01, 0xEB, 0x1E, 0x10,  // ........
                /* 0360 */  0xD6, 0x87, 0x0E, 0xE0, 0x21, 0xFB, 0x21, 0xA0,  // ....!.!.
                /* 0368 */  0x33, 0x8C, 0x25, 0x83, 0xC8, 0xC6, 0xB9, 0x86,  // 3.%.....
                /* 0370 */  0x8E, 0xD1, 0xE2, 0x17, 0xAA, 0x9B, 0x42, 0xEC,  // ......B.
                /* 0378 */  0x83, 0xE1, 0xB2, 0x81, 0x04, 0xEA, 0xE1, 0x5A,  // .......Z
                /* 0380 */  0x30, 0x85, 0x44, 0xD1, 0x68, 0x34, 0x06, 0x26,  // 0.D.h4.&
                /* 0388 */  0x30, 0x82, 0x33, 0x88, 0x01, 0x9D, 0x11, 0x42,  // 0.3....B
                /* 0390 */  0x87, 0x32, 0x9C, 0x8A, 0xF3, 0x10, 0xEA, 0xFF,  // .2......
                /* 0398 */  0x4F, 0x30, 0xD4, 0x8D, 0x89, 0xCE, 0xCE, 0xF3,  // O0......
                /* 03A0 */  0xE7, 0xB7, 0x11, 0x9F, 0x08, 0x0C, 0xEC, 0x2B,  // .......+
                /* 03A8 */  0xC4, 0x5B, 0x06, 0x58, 0x86, 0xE5, 0xC5, 0x3D,  // .[.X...=
                /* 03B0 */  0x01, 0x1C, 0xE3, 0x49, 0x26, 0xA8, 0xE6, 0x58,  // ...I&..X
                /* 03B8 */  0x83, 0x9A, 0x83, 0xAF, 0x02, 0x6F, 0x64, 0x26,  // .....od&
                /* 03C0 */  0xF0, 0x15, 0x0C, 0x6C, 0xA7, 0x19, 0x8C, 0xBE,  // ...l....
                /* 03C8 */  0x3B, 0x01, 0x28, 0x80, 0x7C, 0x14, 0xF0, 0x7D,  // ;.(.|..}
                /* 03D0 */  0xF9, 0x6D, 0x80, 0xCD, 0xE2, 0x95, 0xD9, 0x68,  // .m.....h
                /* 03D8 */  0x3E, 0x7F, 0x22, 0x86, 0x8E, 0x12, 0x33, 0x74,  // >."...3t
                /* 03E0 */  0x0A, 0xE2, 0xA1, 0x3B, 0xE8, 0xD0, 0xD1, 0xC7,  // ...;....
                /* 03E8 */  0x01, 0x9F, 0xAC, 0x70, 0xC1, 0x0E, 0x5F, 0xD0,  // ...p.._.
                /* 03F0 */  0x26, 0x77, 0xB4, 0x27, 0xE6, 0x59, 0x78, 0x9E,  // &w.'.Yx.
                /* 03F8 */  0xB8, 0xB9, 0x83, 0xE9, 0x88, 0x04, 0x63, 0xF0,  // ......c.
                /* 0400 */  0x98, 0xC9, 0x83, 0x59, 0xE0, 0xE4, 0x41, 0xF1,  // ...Y..A.
                /* 0408 */  0xFF, 0x9F, 0x3C, 0x4C, 0x78, 0x4C, 0xD8, 0xC3,  // ..<LxL..
                /* 0410 */  0x21, 0x3D, 0x74, 0x78, 0x64, 0x7C, 0x9C, 0x3E,  // !=txd|.>
                /* 0418 */  0xFD, 0x30, 0xEC, 0xD3, 0x39, 0x97, 0xA2, 0x67,  // .0..9..g
                /* 0420 */  0xA4, 0x3B, 0xC6, 0x33, 0x17, 0x06, 0xD6, 0x23,  // .;.3...#
                /* 0428 */  0xE7, 0xB0, 0x46, 0x0B, 0x7B, 0xC0, 0xCF, 0x21,  // ..F.{..!
                /* 0430 */  0xBE, 0xC3, 0xF8, 0xC0, 0xC3, 0x60, 0x7D, 0x7A,  // .....`}z
                /* 0438 */  0x01, 0xC7, 0xF1, 0x0B, 0xFE, 0x69, 0x00, 0x3C,  // .....i.<
                /* 0440 */  0x07, 0x10, 0x8F, 0xE1, 0x05, 0x84, 0x1F, 0x5F,  // ......._
                /* 0448 */  0x74, 0xFE, 0xA5, 0x42, 0x17, 0x27, 0x79, 0x30,  // t..B.'y0
                /* 0450 */  0xA8, 0xD3, 0x14, 0xE0, 0xEA, 0xF4, 0x06, 0x9E,  // ........
                /* 0458 */  0xAB, 0x3E, 0xEE, 0x2C, 0x85, 0xFB, 0xFF, 0x9F,  // .>.,....
                /* 0460 */  0xA5, 0x60, 0x1C, 0x7E, 0x7D, 0x81, 0xF7, 0x5D,  // .`.~}..]
                /* 0468 */  0xCA, 0x08, 0x07, 0xF2, 0x2C, 0x05, 0xF6, 0xD8,  // ....,...
                /* 0470 */  0xCF, 0x10, 0x1D, 0x02, 0x7C, 0x96, 0x02, 0xF8,  // ....|...
                /* 0478 */  0xF1, 0xFA, 0xF0, 0x79, 0x06, 0x6E, 0xE0, 0xD3,  // ...y.n..
                /* 0480 */  0x2F, 0xD0, 0xFA, 0xFF, 0x9F, 0x42, 0xC0, 0x7F,  // /....B..
                /* 0488 */  0x8C, 0xF0, 0x11, 0x07, 0x77, 0xF4, 0x05, 0x6E,  // ....w..n
                /* 0490 */  0x07, 0x63, 0x7E, 0xC6, 0xC0, 0x1D, 0xC7, 0x80,  // .c~.....
                /* 0498 */  0xC7, 0xC9, 0x19, 0x77, 0x9A, 0xF0, 0x10, 0xF8,  // ...w....
                /* 04A0 */  0x00, 0x5A, 0x9D, 0x1E, 0x39, 0xF5, 0x9C, 0x12,  // .Z..9...
                /* 04A8 */  0xEE, 0x38, 0xC0, 0xA7, 0x84, 0x1B, 0x00, 0x26,  // .8.....&
                /* 04B0 */  0xC0, 0x19, 0x13, 0x50, 0xF5, 0xFF, 0x3F, 0x63,  // ...P..?c
                /* 04B8 */  0x02, 0x63, 0x90, 0x08, 0xEF, 0x0A, 0x51, 0xDF,  // .c....Q.
                /* 04C0 */  0x91, 0x0D, 0xF1, 0x8C, 0xCC, 0x70, 0xDE, 0x1A,  // .....p..
                /* 04C8 */  0x1E, 0x5F, 0x9E, 0x91, 0xC1, 0x79, 0xC6, 0x04,  // ._...y..
                /* 04D0 */  0xF8, 0xF3, 0xFF, 0x3F, 0xD2, 0x63, 0x6F, 0x0A,  // ...?.co.
                /* 04D8 */  0xC1, 0x9F, 0x42, 0x80, 0x89, 0xF8, 0x33, 0x26,  // ..B...3&
                /* 04E0 */  0x15, 0x7E, 0xC6, 0x84, 0x36, 0x17, 0x4F, 0xDB,  // .~..6.O.
                /* 04E8 */  0x67, 0x4C, 0x80, 0x7B, 0xFF, 0xFF, 0x33, 0x26,  // gL.{..3&
                /* 04F0 */  0xE0, 0x3B, 0xF2, 0x19, 0x13, 0xD0, 0x73, 0xA4,  // .;....s.
                /* 04F8 */  0xC2, 0x9D, 0x31, 0xC1, 0x30, 0xCE, 0xF7, 0x27,  // ..1.0..'
                /* 0500 */  0x83, 0x3C, 0x8F, 0xF8, 0x40, 0xE0, 0xA3, 0x0C,  // .<..@...
                /* 0508 */  0x53, 0x68, 0xD3, 0xA7, 0x46, 0xA3, 0x56, 0x0D,  // Sh..F.V.
                /* 0510 */  0xCA, 0xD4, 0x28, 0xD3, 0xA0, 0x56, 0x9F, 0x4A,  // ..(..V.J
                /* 0518 */  0x8D, 0x19, 0x3B, 0x3A, 0x59, 0xC4, 0x5A, 0x35,  // ..;:Y.Z5
                /* 0520 */  0x58, 0x87, 0x5A, 0xAF, 0x40, 0x2C, 0xE9, 0x89,  // X.Z.@,..
                /* 0528 */  0x21, 0x10, 0xFF, 0xFF, 0x45, 0x79, 0x00, 0x61,  // !...Ey.a
                /* 0530 */  0x71, 0x4D, 0x80, 0x30, 0xE1, 0xAB, 0x12, 0x88,  // qM.0....
                /* 0538 */  0x63, 0x83, 0x50, 0xB1, 0x3A, 0x20, 0x1A, 0x19,  // c.P.: ..
                /* 0540 */  0xA2, 0x41, 0x04, 0xE4, 0x10, 0x3E, 0x80, 0x58,  // .A...>.X
                /* 0548 */  0x24, 0x10, 0x81, 0x13, 0x25, 0xA0, 0xD4, 0x09,  // $...%...
                /* 0550 */  0x08, 0x13, 0xBA, 0x16, 0x81, 0x58, 0x9E, 0x17,  // .....X..
                /* 0558 */  0x10, 0x16, 0x0E, 0x84, 0x4A, 0x32, 0x03, 0xCE,  // ....J2..
                /* 0560 */  0xF4, 0x81, 0x08, 0xC8, 0x52, 0x5F, 0x21, 0x02,  // ....R_!.
                /* 0568 */  0xB2, 0x70, 0x10, 0x01, 0xF9, 0xFF, 0x0F         // .p.....
            })
        }
    }

    Mutex (WMIS, 0x01)
    Name (WM00, Zero)
    Method (WM02, 0, NotSerialized)
    {
        SX10 ()
        SX30 (Zero)
        SX11 ()
        WM00 = SX42 ()
        SX12 ()
    }

    Method (WM03, 3, NotSerialized)
    {
        OperationRegion (WWPR, SystemMemory, Arg0, One)
        Field (WWPR, ByteAcc, Lock, Preserve)
        {
            MEMW,   8
        }

        CreateByteField (Arg1, Arg2, WVAL)
        MEMW = WVAL /* \WM03.WVAL */
    }

    Method (WM05, 3, NotSerialized)
    {
        OperationRegion (WWPR, SystemMemory, Arg0, 0x04)
        Field (WWPR, ByteAcc, Lock, Preserve)
        {
            MW32,   32
        }

        CreateDWordField (Arg1, Arg2, WVAL)
        MW32 = WVAL /* \WM05.WVAL */
    }

    Method (WM04, 3, NotSerialized)
    {
        OperationRegion (WRPR, SystemMemory, Arg0, One)
        Field (WRPR, ByteAcc, Lock, Preserve)
        {
            MEMR,   8
        }

        CreateByteField (Arg1, Arg2, WVAL)
        WVAL = MEMR /* \WM04.MEMR */
        MEMR = Zero
    }

    Method (WM06, 3, NotSerialized)
    {
        OperationRegion (WRPR, SystemMemory, Arg0, 0x04)
        Field (WRPR, ByteAcc, Lock, Preserve)
        {
            MR32,   32
        }

        CreateDWordField (Arg1, Arg2, WVAL)
        WVAL = MR32 /* \WM06.MR32 */
        MR32 = Zero
    }

    Method (WM07, 2, NotSerialized)
    {
        If ((Arg1 <= 0x0100))
        {
            Local0 = WM00 /* \WM00 */
            Local1 = Zero
            While ((Local1 < Arg1))
            {
                WM05 (Local0, Arg0, Local1)
                Local0 += 0x04
                Local1 += 0x04
            }

            SXX6 (0x9A, Zero)
            Local0 = WM00 /* \WM00 */
            Local1 = Zero
            While ((Local1 < Arg1))
            {
                WM06 (Local0, Arg0, Local1)
                Local0 += 0x04
                Local1 += 0x04
            }
        }

        Return (Arg0)
    }

    Method (WMI, 2, NotSerialized)
    {
        Acquire (WMIS, 0xFFFF)
        If ((WM00 == Zero))
        {
            WM02 ()
        }

        WM07 (Arg0, Arg1)
        Release (WMIS)
        Return (Arg0)
    }

    Scope (_PR)
    {
        Processor (CPU1, 0x01, 0x00000810, 0x06){}
        Processor (CPU2, 0x02, 0x00000000, 0x00){}
        Processor (CPU3, 0x03, 0x00000000, 0x00){}
        Processor (CPU4, 0x04, 0x00000000, 0x00){}
        Processor (CPU5, 0x05, 0x00000000, 0x00){}
        Processor (CPU6, 0x06, 0x00000000, 0x00){}
        Processor (CPU7, 0x07, 0x00000000, 0x00){}
        Processor (CPU8, 0x08, 0x00000000, 0x00){}
        Processor (CPU9, 0x09, 0x00000000, 0x00){}
        Processor (CP10, 0x0A, 0x00000000, 0x00){}
        Processor (CP11, 0x0B, 0x00000000, 0x00){}
        Processor (CP12, 0x0C, 0x00000000, 0x00){}
        Processor (CP13, 0x0D, 0x00000000, 0x00){}
        Processor (CP14, 0x0E, 0x00000000, 0x00){}
        Processor (CP15, 0x0F, 0x00000000, 0x00){}
        Processor (CP16, 0x10, 0x00000000, 0x00){}
        Processor (CP17, 0x11, 0x00000000, 0x00){}
        Processor (CP18, 0x12, 0x00000000, 0x00){}
        Processor (CP19, 0x13, 0x00000000, 0x00){}
        Processor (CP20, 0x14, 0x00000000, 0x00){}
        Processor (CP21, 0x15, 0x00000000, 0x00){}
        Processor (CP22, 0x16, 0x00000000, 0x00){}
        Processor (CP23, 0x17, 0x00000000, 0x00){}
        Processor (CP24, 0x18, 0x00000000, 0x00){}
        Processor (CP25, 0x19, 0x00000000, 0x00){}
        Processor (CP26, 0x1A, 0x00000000, 0x00){}
        Processor (CP27, 0x1B, 0x00000000, 0x00){}
        Processor (CP28, 0x1C, 0x00000000, 0x00){}
        Processor (CP29, 0x1D, 0x00000000, 0x00){}
        Processor (CP30, 0x1E, 0x00000000, 0x00){}
        Processor (CP31, 0x1F, 0x00000000, 0x00){}
        Processor (CP32, 0x20, 0x00000000, 0x00){}
    }

    Scope (\)
    {
        Name (SSTX, Zero)
        Method (_PTS, 1, NotSerialized)  // _PTS: Prepare To Sleep
        {
            PSKM (Arg0)
        }
    }

    Method (_GPE._L02, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
    {
        Notify (\_SB.AMW0, 0xD0) // Hardware-Specific
        Local0 = GST0 /* \GST0 */
        Local0 &= 0x04
        GST0 = Local0
    }

    Method (_GPE._L08, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
    {
        GPKM ()
        If (~(SSTX == One))
        {
            Notify (\_SB.VBTN, 0x02) // Device Wake
        }

        Notify (\_SB.PCI0.ISA.KBD, 0x02) // Device Wake
    }

    Method (_GPE._L18, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
    {
        LIDP ^= One
        PME2 |= One
        If ((\_SB.PCI0.PCI1.XME1 () == One))
        {
            Notify (\_SB.PCI0.PCI1, 0x02) // Device Wake
        }
    }

    Method (_GPE._L1B, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
    {
        LIDP ^= 0x08
        PME2 |= One
        Notify (\_SB.PCI0.PCI5, 0x02) // Device Wake
    }

    Method (_GPE._L1C, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
    {
        LIDP ^= 0x08
        PME2 |= One
        If ((\_SB.PCI0.PCI2.XME2 () == One))
        {
            Notify (\_SB.PCI0.PCI2, 0x02) // Device Wake
        }
        ElseIf ((\_SB.PCI0.PCI3.XME3 () == One))
        {
            Notify (\_SB.PCI0.PCI3, 0x02) // Device Wake
        }
    }

    Method (_GPE._L1D, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
    {
        LIDP ^= 0x20
    }

    Method (_GPE._L1F, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
    {
        LIDP ^= 0x08
        PME2 |= One
        If ((\_SB.PCI7.PCIB.XMEB () == One))
        {
            Notify (\_SB.PCI7.PCIB, 0x02) // Device Wake
        }
        ElseIf ((\_SB.PCI7.PCIA.XMEA () == One))
        {
            Notify (\_SB.PCI7.PCIA, 0x02) // Device Wake
        }
        ElseIf ((\_SB.PCI7.PCI9.XME9 () == One))
        {
            Notify (\_SB.PCI7.PCI9, 0x02) // Device Wake
        }
    }

    Method (_WAK, 1, NotSerialized)  // _WAK: Wake
    {
        If ((Arg0 == 0x04))
        {
            GUSB ()
        }
        ElseIf ((Arg0 == 0x03))
        {
            If ((0x20 & CMRD (0x49)))
            {
                GUSB ()
            }
        }

        CMWR (0x49, (0xDF & CMRD (0x49)))
        If (((PMS2 & One) | ((!HACK () & (GLBT & 
            0x11)) | (!HACK () & (THRP & 0x18)))))
        {
            Notify (\_SB.VBTN, 0x02) // Device Wake
        }

        Return (Zero)
    }

    Scope (_SI)
    {
        Method (_SST, 1, NotSerialized)  // _SST: System Status
        {
            SSTX = Arg0
            If ((Arg0 == 0x03))
            {
                LED2 &= 0xFD
            }

            If ((Arg0 == One))
            {
                LED2 |= 0x02
            }
        }
    }

    Scope (_SB)
    {
        Device (PCI0)
        {
            Name (_HID, EisaId ("PNP0A03") /* PCI Bus */)  // _HID: Hardware ID
            Name (_UID, 0x04)  // _UID: Unique ID
            Name (_BBN, Zero)  // _BBN: BIOS Bus Number
            Name (_ADR, Zero)  // _ADR: Address
            Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
            {
                0x0D, 
                0x05
            })
            Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
            {
                Return (One)
            }

            Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
            {
                If (HACK ())
                {
                    Return (0x03)
                }
                Else
                {
                    Return (0x02)
                }
            }

            Name (PIC0, Package (0x40)
            {
                Package (0x04)
                {
                    0xFFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    0x02, 
                    LNKG, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001AFFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001AFFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001AFFFF, 
                    0x02, 
                    LNKG, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001AFFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001BFFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001CFFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001CFFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001CFFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001CFFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001DFFFF, 
                    Zero, 
                    LNKH, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001DFFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001DFFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001DFFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001FFFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001FFFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x001FFFFF, 
                    0x02, 
                    LNKE, , 
                    Zero
                }
            })
            Name (API0, Package (0x40)
            {
                Package (0x04)
                {
                    0xFFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x001AFFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x001AFFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x001AFFFF, 
                    0x02, 
                    Zero, 
                    0x16
                }, 

                Package (0x04)
                {
                    0x001AFFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x001BFFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x001CFFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x001CFFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x001CFFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x001CFFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x001DFFFF, 
                    Zero, 
                    Zero, 
                    0x17
                }, 

                Package (0x04)
                {
                    0x001DFFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x001DFFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x001DFFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x001FFFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x001FFFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x001FFFFF, 
                    0x02, 
                    Zero, 
                    0x14
                }
            })
            Device (PCI1)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x00010000
                    Return (Local0)
                }

                Name (_UID, 0x20)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x18, 
                    0x05
                })
                OperationRegion (PERS, PCI_Config, 0x94, 0x02)
                Field (PERS, ByteAcc, NoLock, Preserve)
                {
                    PER0,   8, 
                    PER1,   8
                }

                Method (XME1, 0, NotSerialized)
                {
                    Local0 = PER1 /* \_SB_.PCI0.PCI1.PER1 */
                    Local0 &= 0x80
                    PER1 = Local0
                    Return (Local0)
                }

                Name (PIC1, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        LNKB, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        LNKC, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        LNKD, , 
                        Zero
                    }
                })
                Name (API1, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x1C
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        Zero, 
                        0x28
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        Zero, 
                        0x29
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        Zero, 
                        0x2F
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = API1 /* \_SB_.PCI0.PCI1.API1 */
                    If (!PICF)
                    {
                        Local0 = PIC1 /* \_SB_.PCI0.PCI1.PIC1 */
                    }

                    Return (Local0)
                }
            }

            Device (PCI2)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x00030000
                    Return (Local0)
                }

                Name (_UID, 0x21)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x1C, 
                    0x05
                })
                OperationRegion (RSTS, PCI_Config, 0xB0, 0x04)
                Field (RSTS, ByteAcc, NoLock, Preserve)
                {
                    PID0,   8, 
                    PID1,   8, 
                    PMXS,   8, 
                    PNUS,   8
                }

                Method (XME2, 0, NotSerialized)
                {
                    Local0 = PMXS /* \_SB_.PCI0.PCI2.PMXS */
                    Local0 &= One
                    PMXS = Local0
                    Return (Local0)
                }

                Name (PIC2, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        LNKB, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        LNKC, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        LNKD, , 
                        Zero
                    }
                })
                Name (API2, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x18
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        Zero, 
                        0x22
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        Zero, 
                        0x23
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        Zero, 
                        0x24
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = API2 /* \_SB_.PCI0.PCI2.API2 */
                    If (!PICF)
                    {
                        Local0 = PIC2 /* \_SB_.PCI0.PCI2.PIC2 */
                    }

                    Return (Local0)
                }
            }

            Device (PCI3)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x00070000
                    Return (Local0)
                }

                Name (_UID, 0x22)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x1C, 
                    0x05
                })
                OperationRegion (RSTS, PCI_Config, 0xB0, 0x04)
                Field (RSTS, ByteAcc, NoLock, Preserve)
                {
                    PID0,   8, 
                    PID1,   8, 
                    PMXS,   8, 
                    PNUS,   8
                }

                Method (XME3, 0, NotSerialized)
                {
                    Local0 = PMXS /* \_SB_.PCI0.PCI3.PMXS */
                    Local0 &= One
                    PMXS = Local0
                    If (Local0)
                    {
                        Return (One)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }

                Name (PIC3, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        LNKB, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        LNKC, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        LNKD, , 
                        Zero
                    }
                })
                Name (API3, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x1E
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        Zero, 
                        0x25
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        Zero, 
                        0x27
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        Zero, 
                        0x26
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = API3 /* \_SB_.PCI0.PCI3.API3 */
                    If (!PICF)
                    {
                        Local0 = PIC3 /* \_SB_.PCI0.PCI3.PIC3 */
                    }

                    Return (Local0)
                }
            }

            Device (PCI4)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x001C0000
                    Return (Local0)
                }

                Name (_UID, 0x23)  // _UID: Unique ID
                Name (PIC4, Package (0x01)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }
                })
                Name (API4, Package (0x01)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x10
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = API4 /* \_SB_.PCI0.PCI4.API4 */
                    If (!PICF)
                    {
                        Local0 = PIC4 /* \_SB_.PCI0.PCI4.PIC4 */
                    }

                    Return (Local0)
                }
            }

            Device (PCI5)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x001C0005
                    Return (Local0)
                }

                Name (_UID, 0x24)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x1B, 
                    0x05
                })
                OperationRegion (RSTS, PCI_Config, 0x60, 0x04)
                Field (RSTS, ByteAcc, NoLock, Preserve)
                {
                    PID0,   8, 
                    PID1,   8, 
                    PMXS,   8, 
                    PNUS,   8
                }

                Method (XME5, 0, NotSerialized)
                {
                    Local0 = PMXS /* \_SB_.PCI0.PCI5.PMXS */
                    Local0 &= One
                    PMXS = Local0
                    If (Local0)
                    {
                        Return (One)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }

                Name (PIC5, Package (0x01)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKB, , 
                        Zero
                    }
                })
                Name (API5, Package (0x01)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x11
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = API5 /* \_SB_.PCI0.PCI5.API5 */
                    If (!PICF)
                    {
                        Local0 = PIC5 /* \_SB_.PCI0.PCI5.PIC5 */
                    }

                    Return (Local0)
                }
            }

            Device (PCI6)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x001E0000
                    Return (Local0)
                }

                Name (_UID, 0x25)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x0B, 
                    0x05
                })
                Name (PIC6, Package (0x05)
                {
                    Package (0x04)
                    {
                        0x000AFFFF, 
                        Zero, 
                        LNKC, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0x0004FFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0x0004FFFF, 
                        One, 
                        LNKB, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0x0004FFFF, 
                        0x02, 
                        LNKC, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0x0004FFFF, 
                        0x03, 
                        LNKD, , 
                        Zero
                    }
                })
                Name (API6, Package (0x05)
                {
                    Package (0x04)
                    {
                        0x000AFFFF, 
                        Zero, 
                        Zero, 
                        0x12
                    }, 

                    Package (0x04)
                    {
                        0x0004FFFF, 
                        Zero, 
                        Zero, 
                        0x10
                    }, 

                    Package (0x04)
                    {
                        0x0004FFFF, 
                        One, 
                        Zero, 
                        0x11
                    }, 

                    Package (0x04)
                    {
                        0x0004FFFF, 
                        0x02, 
                        Zero, 
                        0x12
                    }, 

                    Package (0x04)
                    {
                        0x0004FFFF, 
                        0x03, 
                        Zero, 
                        0x13
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = API6 /* \_SB_.PCI0.PCI6.API6 */
                    If (!PICF)
                    {
                        Local0 = PIC6 /* \_SB_.PCI0.PCI6.PIC6 */
                    }

                    Return (Local0)
                }
            }
        }

            /*
             * Root bridge resources for the active Root Port 3 / RX 570 path.
             * The 12-18 GiB prefetchable aperture matches the Linux-forced
             * target map; PCI0 bus range is kept at 00-1F for the existing
             * PCI0 root-port topology. Other PCI root (PCI7) is untouched.
             */
            Method (_CRS, 0, NotSerialized)
            {
                Return (ResourceTemplate ()
                {
                    WordBusNumber (ResourceProducer, MinFixed, MaxFixed, PosDecode,
                        0x0000, 0x0000, 0x001F, 0x0000, 0x0020)

                    WordIO (ResourceProducer, MinFixed, MaxFixed, PosDecode, EntireRange,
                        0x0000, 0x0D00, 0x0EFF, 0x0000, 0x0200)

                    WordIO (ResourceProducer, MinFixed, MaxFixed, PosDecode, EntireRange,
                        0x0000, 0xD000, 0xDFFF, 0x0000, 0x1000)

                    DWordMemory (ResourceProducer, PosDecode, MinFixed, MaxFixed,
                        NonCacheable, ReadWrite,
                        0x00000000, 0xDC000000, 0xDC0FFFFF, 0x00000000, 0x00100000)

                    DWordMemory (ResourceProducer, PosDecode, MinFixed, MaxFixed,
                        NonCacheable, ReadWrite,
                        0x00000000, 0xE0000000, 0xF7FFFFFF, 0x00000000, 0x18000000)

                    QWordMemory (ResourceProducer, PosDecode, MinFixed, MaxFixed,
                        Prefetchable, ReadWrite,
                        0x0000000000000000,
                        0x0000000300000000,
                        0x000000047FFFFFFF,
                        0x0000000000000000,
                        0x0000000180000000)
                })
            }

        Device (PCI7)
        {
            Name (_HID, EisaId ("PNP0A03") /* PCI Bus */)  // _HID: Hardware ID
            Name (_UID, 0x26)  // _UID: Unique ID
            Name (_BBN, 0x20)  // _BBN: BIOS Bus Number
            Name (_ADR, Zero)  // _ADR: Address
            Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
            {
                Return (One)
            }

            Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
            {
                If (HACK ())
                {
                    Return (0x03)
                }
                Else
                {
                    Return (0x02)
                }
            }

            Name (PIC7, Package (0x30)
            {
                Package (0x04)
                {
                    0xFFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    Zero, 
                    LNKA, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    One, 
                    LNKB, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    0x02, 
                    LNKC, , 
                    Zero
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    0x03, 
                    LNKD, , 
                    Zero
                }
            })
            Name (API7, Package (0x30)
            {
                Package (0x04)
                {
                    0xFFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0xFFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0001FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0002FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0003FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0004FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0005FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0006FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0007FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0008FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0009FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x000AFFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    Zero, 
                    Zero, 
                    0x10
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    One, 
                    Zero, 
                    0x11
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    0x02, 
                    Zero, 
                    0x12
                }, 

                Package (0x04)
                {
                    0x0016FFFF, 
                    0x03, 
                    Zero, 
                    0x13
                }
            })
            Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
            {
                Local0 = API7 /* \_SB_.PCI7.API7 */
                If (!PICF)
                {
                    Local0 = PIC7 /* \_SB_.PCI7.PIC7 */
                }

                Return (Local0)
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (MEMS, Buffer (0x76)
                {
                    /* 0000 */  0x88, 0x0D, 0x00, 0x02, 0x0C, 0x00, 0x00, 0x00,  // ........
                    /* 0008 */  0x20, 0x00, 0x3D, 0x00, 0x00, 0x00, 0x1E, 0x00,  //  .=.....
                    /* 0010 */  0x88, 0x0D, 0x00, 0x01, 0x00, 0x03, 0x00, 0x00,  // ........
                    /* 0018 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                    /* 0020 */  0x87, 0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,  // ........
                    /* 0028 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                    /* 0030 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                    /* 0038 */  0x00, 0x00, 0x88, 0x0D, 0x00, 0x01, 0x0C, 0x03,  // ........
                    /* 0040 */  0x00, 0x00, 0xB0, 0x03, 0xBB, 0x03, 0x00, 0x00,  // ........
                    /* 0048 */  0x0C, 0x00, 0x88, 0x0D, 0x00, 0x01, 0x0C, 0x03,  // ........
                    /* 0050 */  0x00, 0x00, 0xC0, 0x03, 0xDF, 0x03, 0x00, 0x00,  // ........
                    /* 0058 */  0x20, 0x00, 0x87, 0x17, 0x00, 0x00, 0x0C, 0x03,  //  .......
                    /* 0060 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0A, 0x00,  // ........
                    /* 0068 */  0xFF, 0xFF, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                    /* 0070 */  0x00, 0x00, 0x02, 0x00, 0x79, 0x00               // ....y.
                })
                If ((GMX1 () != Zero))
                {
                    CreateDWordField (MEMS, 0x2A, MP1N)
                    CreateDWordField (MEMS, 0x2E, MP1X)
                    CreateDWordField (MEMS, 0x36, MP1L)
                    MP1N = GMI1 ()
                    MP1X = GMX1 ()
                    MP1L = (MP1X - MP1N) /* \_SB_.PCI7._CRS.MP1N */
                    MP1L++
                }

                If ((GIX1 () != Zero))
                {
                    CreateWordField (MEMS, 0x18, IP1N)
                    CreateWordField (MEMS, 0x1A, IP1X)
                    CreateWordField (MEMS, 0x1E, IP1L)
                    IP1N = GIB1 ()
                    IP1X = GIX1 ()
                    IP1L = (IP1X - IP1N) /* \_SB_.PCI7._CRS.IP1N */
                    IP1L++
                }

                Local0 = CMRD (0x74)
                If ((Local0 < 0x20))
                {
                    CreateWordField (MEMS, 0x42, VG1N)
                    CreateWordField (MEMS, 0x44, VG1X)
                    CreateWordField (MEMS, 0x48, VG1L)
                    CreateWordField (MEMS, 0x52, VG2N)
                    CreateWordField (MEMS, 0x54, VG2X)
                    CreateWordField (MEMS, 0x58, VG2L)
                    CreateWordField (MEMS, 0x64, VGMN)
                    CreateWordField (MEMS, 0x68, VGMX)
                    CreateWordField (MEMS, 0x70, VGML)
                    VG1N = Zero
                    VG1X = Zero
                    VG1L = Zero
                    VG2N = Zero
                    VG2X = Zero
                    VG2L = Zero
                    VGMN = Zero
                    VGMX = Zero
                    VGML = Zero
                }

                Return (MEMS) /* \_SB_.PCI7._CRS.MEMS */
            }

            Device (PCI8)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x00010000
                    Return (Local0)
                }

                Name (_UID, 0x27)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x18, 
                    0x05
                })
                OperationRegion (RSTS, PCI_Config, 0xB0, 0x04)
                Field (RSTS, ByteAcc, NoLock, Preserve)
                {
                    PID0,   8, 
                    PID1,   8, 
                    PMXS,   8, 
                    PNUS,   8
                }

                Method (XME8, 0, NotSerialized)
                {
                    Local0 = PMXS /* \_SB_.PCI7.PCI8.PMXS */
                    Local0 &= One
                    PMXS = Local0
                    If (Local0)
                    {
                        Return (One)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }

                Name (PIC8, Package (0x01)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }
                })
                Name (API8, Package (0x01)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x34
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = API8 /* \_SB_.PCI7.PCI8.API8 */
                    If (!PICF)
                    {
                        Local0 = PIC8 /* \_SB_.PCI7.PCI8.PIC8 */
                    }

                    Return (Local0)
                }
            }

            Device (PCI9)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x00030000
                    Return (Local0)
                }

                Name (_UID, 0x28)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x1F, 
                    0x05
                })
                OperationRegion (RSTS, PCI_Config, 0xB0, 0x04)
                Field (RSTS, ByteAcc, NoLock, Preserve)
                {
                    PID0,   8, 
                    PID1,   8, 
                    PMXS,   8, 
                    PNUS,   8
                }

                Method (XME9, 0, NotSerialized)
                {
                    Local0 = PMXS /* \_SB_.PCI7.PCI9.PMXS */
                    Local0 &= One
                    PMXS = Local0
                    If (Local0)
                    {
                        Return (One)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }

                Name (PIC9, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        LNKB, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        LNKC, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        LNKD, , 
                        Zero
                    }
                })
                Name (API9, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x30
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        Zero, 
                        0x3A
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        Zero, 
                        0x3B
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        Zero, 
                        0x3C
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = API9 /* \_SB_.PCI7.PCI9.API9 */
                    If (!PICF)
                    {
                        Local0 = PIC9 /* \_SB_.PCI7.PCI9.PIC9 */
                    }

                    Return (Local0)
                }
            }

            Device (PCIA)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x00070000
                    Return (Local0)
                }

                Name (_UID, 0x29)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x1F, 
                    0x05
                })
                OperationRegion (RSTS, PCI_Config, 0xB0, 0x04)
                Field (RSTS, ByteAcc, NoLock, Preserve)
                {
                    PID0,   8, 
                    PID1,   8, 
                    PMXS,   8, 
                    PNUS,   8
                }

                Method (XMEA, 0, NotSerialized)
                {
                    Local0 = PMXS /* \_SB_.PCI7.PCIA.PMXS */
                    Local0 &= One
                    PMXS = Local0
                    If (Local0)
                    {
                        Return (One)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }

                Name (PICA, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        LNKB, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        LNKC, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        LNKD, , 
                        Zero
                    }
                })
                Name (APIA, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x36
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        Zero, 
                        0x3D
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        Zero, 
                        0x3F
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        Zero, 
                        0x3E
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = APIA /* \_SB_.PCI7.PCIA.APIA */
                    If (!PICF)
                    {
                        Local0 = PICA /* \_SB_.PCI7.PCIA.PICA */
                    }

                    Return (Local0)
                }
            }

            Device (PCIB)
            {
                Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
                {
                    Return (One)
                }

                Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S4D, 0, NotSerialized)  // _S4D: S4 Device State
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_S5D, 0, NotSerialized)
                {
                    If (HACK ())
                    {
                        Return (0x03)
                    }
                    Else
                    {
                        Return (0x02)
                    }
                }

                Method (_ADR, 0, NotSerialized)  // _ADR: Address
                {
                    Local0 = 0x00090000
                    Return (Local0)
                }

                Name (_UID, 0x2A)  // _UID: Unique ID
                Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
                {
                    0x1F, 
                    0x05
                })
                OperationRegion (RSTS, PCI_Config, 0xB0, 0x04)
                Field (RSTS, ByteAcc, NoLock, Preserve)
                {
                    PID0,   8, 
                    PID1,   8, 
                    PMXS,   8, 
                    PNUS,   8
                }

                Method (XMEB, 0, NotSerialized)
                {
                    Local0 = PMXS /* \_SB_.PCI7.PCIB.PMXS */
                    Local0 &= One
                    PMXS = Local0
                    If (Local0)
                    {
                        Return (One)
                    }
                    Else
                    {
                        Return (Zero)
                    }
                }

                Name (PICB, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        LNKA, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        LNKB, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        LNKC, , 
                        Zero
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        LNKD, , 
                        Zero
                    }
                })
                Name (APIB, Package (0x04)
                {
                    Package (0x04)
                    {
                        0xFFFF, 
                        Zero, 
                        Zero, 
                        0x38
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        One, 
                        Zero, 
                        0x42
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x02, 
                        Zero, 
                        0x47
                    }, 

                    Package (0x04)
                    {
                        0xFFFF, 
                        0x03, 
                        Zero, 
                        0x41
                    }
                })
                Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
                {
                    Local0 = APIB /* \_SB_.PCI7.PCIB.APIB */
                    If (!PICF)
                    {
                        Local0 = PICB /* \_SB_.PCI7.PCIB.PICB */
                    }

                    Return (Local0)
                }
            }
        }
    }

    Scope (_SB.PCI0)
    {
        Name (SLIC, Buffer (0x9D)
        {
            /* 0000 */  0x39, 0x38, 0x37, 0x31, 0x33, 0x34, 0x35, 0x31,  // 98713451
            /* 0008 */  0x32, 0x37, 0x38, 0x31, 0x47, 0x65, 0x6E, 0x75,  // 2781Genu
            /* 0010 */  0x69, 0x6E, 0x65, 0x20, 0x4E, 0x56, 0x49, 0x44,  // ine NVID
            /* 0018 */  0x49, 0x41, 0x20, 0x43, 0x65, 0x72, 0x74, 0x69,  // IA Certi
            /* 0020 */  0x66, 0x69, 0x65, 0x64, 0x20, 0x53, 0x4C, 0x49,  // fied SLI
            /* 0028 */  0x20, 0x52, 0x65, 0x61, 0x64, 0x79, 0x20, 0x4D,  //  Ready M
            /* 0030 */  0x6F, 0x74, 0x68, 0x65, 0x72, 0x62, 0x6F, 0x61,  // otherboa
            /* 0038 */  0x72, 0x64, 0x20, 0x66, 0x6F, 0x72, 0x20, 0x44,  // rd for D
            /* 0040 */  0x45, 0x4C, 0x4C, 0x20, 0x50, 0x52, 0x45, 0x43,  // ELL PREC
            /* 0048 */  0x49, 0x53, 0x49, 0x4F, 0x4E, 0x20, 0x54, 0x37,  // ISION T7
            /* 0050 */  0x35, 0x30, 0x30, 0x33, 0x32, 0x38, 0x37, 0x2D,  // 5003287-
            /* 0058 */  0x43, 0x6F, 0x70, 0x79, 0x72, 0x69, 0x67, 0x68,  // Copyrigh
            /* 0060 */  0x74, 0x20, 0x32, 0x30, 0x30, 0x38, 0x20, 0x4E,  // t 2008 N
            /* 0068 */  0x56, 0x49, 0x44, 0x49, 0x41, 0x20, 0x43, 0x6F,  // VIDIA Co
            /* 0070 */  0x72, 0x70, 0x6F, 0x72, 0x61, 0x74, 0x69, 0x6F,  // rporatio
            /* 0078 */  0x6E, 0x20, 0x41, 0x6C, 0x6C, 0x20, 0x52, 0x69,  // n All Ri
            /* 0080 */  0x67, 0x68, 0x74, 0x73, 0x20, 0x52, 0x65, 0x73,  // ghts Res
            /* 0088 */  0x65, 0x72, 0x76, 0x65, 0x64, 0x2D, 0x37, 0x36,  // erved-76
            /* 0090 */  0x35, 0x32, 0x38, 0x39, 0x38, 0x39, 0x31, 0x30,  // 52898910
            /* 0098 */  0x32, 0x33, 0x28, 0x52, 0x29                     // 23(R)
        })
    }

    Device (_SB.PCI0.WMI1)
    {
        Name (_HID, "pnp0c14")  // _HID: Hardware ID
        Name (_UID, "MXM2")  // _UID: Unique ID
        Name (_WDG, Buffer (0x14)
        {
            /* 0000 */  0x3C, 0x5C, 0xCB, 0xF6, 0xAE, 0x9C, 0xBD, 0x4E,  // <\.....N
            /* 0008 */  0xB5, 0x77, 0x93, 0x1E, 0xA3, 0x2A, 0x2C, 0xC0,  // .w...*,.
            /* 0010 */  0x4D, 0x58, 0x01, 0x02                           // MX..
        })
        Method (WMMX, 3, NotSerialized)
        {
            CreateDWordField (Arg2, Zero, FUNC)
            If ((FUNC == 0x41494C53))
            {
                Return (SLIC) /* \_SB_.PCI0.SLIC */
            }

            Return (Zero)
        }
    }

    Scope (\)
    {
        Method (_GPE._L03, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            If (~(SSTX == One))
            {
                Notify (\_SB.VBTN, 0x02) // Device Wake
            }

            Sleep (0x14)
            THRP ^= 0x08
            PME2 |= One
            Notify (\_SB.PCI0.USB0, 0x02) // Device Wake
        }

        Method (_GPE._L04, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            If (~(SSTX == One))
            {
                Notify (\_SB.VBTN, 0x02) // Device Wake
            }

            Sleep (0x14)
            THRP ^= 0x10
            PME2 |= One
            Notify (\_SB.PCI0.USB1, 0x02) // Device Wake
        }

        Method (_GPE._L0C, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            If (~(SSTX == One))
            {
                Notify (\_SB.VBTN, 0x02) // Device Wake
            }

            Sleep (0x14)
            GLBT ^= 0x10
            PME2 |= One
            Notify (\_SB.PCI0.USB2, 0x02) // Device Wake
        }

        Method (_GPE._L0E, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            If (~(SSTX == One))
            {
                Notify (\_SB.VBTN, 0x02) // Device Wake
            }

            Sleep (0x14)
            GLBT ^= 0x40
            PME2 |= One
            Notify (\_SB.PCI0.USB3, 0x02) // Device Wake
        }

        Method (_GPE._L05, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            If (~(SSTX == One))
            {
                Notify (\_SB.VBTN, 0x02) // Device Wake
            }

            Sleep (0x14)
            THRP ^= 0x20
            PME2 |= One
            Notify (\_SB.PCI0.USB4, 0x02) // Device Wake
        }

        Method (_GPE._L20, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            If (~(SSTX == One))
            {
                Notify (\_SB.VBTN, 0x02) // Device Wake
            }

            Sleep (0x14)
            THRP ^= 0x20
            PME2 |= One
            Notify (\_SB.PCI0.USB5, 0x02) // Device Wake
        }

        Method (_GPE._L0D, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            Sleep (0x14)
            GLBT ^= 0x20
            PME2 |= One
            Notify (\_SB.PCI0, 0x02) // Device Wake
        }

        Method (_GPE._L0B, 0, NotSerialized)  // _Lxx: Level-Triggered GPE, xx=0x00-0xFF
        {
            GLBT ^= 0x08
            PME2 |= One
            Notify (\_SB.PCI0.PCI6, 0x02) // Device Wake
        }
    }

    Scope (_SB.PCI0)
    {
        Device (ISA)
        {
            Name (_ADR, 0x001F0000)  // _ADR: Address
            Name (_UID, 0x0A)  // _UID: Unique ID
            OperationRegion (P40C, PCI_Config, 0x60, 0x04)
            OperationRegion (P41C, PCI_Config, 0x68, 0x04)
            Device (MBIO)
            {
                Name (_HID, EisaId ("PNP0C01") /* System Board */)  // _HID: Hardware ID
                Name (_UID, 0x0B)  // _UID: Unique ID
                Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
                {
                    Name (MIO1, Buffer (0x32)
                    {
                        /* 0000 */  0x47, 0x01, 0x62, 0x00, 0x62, 0x00, 0x01, 0x02,  // G.b.b...
                        /* 0008 */  0x47, 0x01, 0x65, 0x00, 0x65, 0x00, 0x01, 0x0B,  // G.e.e...
                        /* 0010 */  0x47, 0x01, 0xE0, 0x00, 0xE0, 0x00, 0x01, 0x10,  // G.......
                        /* 0018 */  0x47, 0x01, 0x00, 0x08, 0x00, 0x08, 0x01, 0x60,  // G......`
                        /* 0020 */  0x47, 0x01, 0x00, 0x0C, 0x00, 0x0C, 0x01, 0x80,  // G.......
                        /* 0028 */  0x47, 0x01, 0x60, 0x08, 0x60, 0x08, 0x01, 0xA0,  // G.`.`...
                        /* 0030 */  0x79, 0x00                                       // y.
                    })
                    Name (MIO2, Buffer (0x42)
                    {
                        /* 0000 */  0x47, 0x01, 0x60, 0x00, 0x60, 0x00, 0x01, 0x01,  // G.`.`...
                        /* 0008 */  0x47, 0x01, 0x64, 0x00, 0x64, 0x00, 0x01, 0x01,  // G.d.d...
                        /* 0010 */  0x47, 0x01, 0x62, 0x00, 0x62, 0x00, 0x01, 0x02,  // G.b.b...
                        /* 0018 */  0x47, 0x01, 0x65, 0x00, 0x65, 0x00, 0x01, 0x0B,  // G.e.e...
                        /* 0020 */  0x47, 0x01, 0xE0, 0x00, 0xE0, 0x00, 0x01, 0x10,  // G.......
                        /* 0028 */  0x47, 0x01, 0x00, 0x08, 0x00, 0x08, 0x01, 0x60,  // G......`
                        /* 0030 */  0x47, 0x01, 0x00, 0x0C, 0x00, 0x0C, 0x01, 0x80,  // G.......
                        /* 0038 */  0x47, 0x01, 0x60, 0x08, 0x60, 0x08, 0x01, 0xA0,  // G.`.`...
                        /* 0040 */  0x79, 0x00                                       // y.
                    })
                    If ((GCKB () | GCMS ()))
                    {
                        Return (MIO1) /* \_SB_.PCI0.ISA_.MBIO._CRS.MIO1 */
                    }
                    Else
                    {
                        Return (MIO2) /* \_SB_.PCI0.ISA_.MBIO._CRS.MIO2 */
                    }
                }
            }
        }
    }

    Scope (_SB.PCI0)
    {
        Device (USB0)
        {
            Name (_ADR, 0x001D0000)  // _ADR: Address
            Name (_UID, 0x05)  // _UID: Unique ID
            Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
            {
                0x03, 
                0x03
            })
            OperationRegion (UPC1, PCI_Config, 0xC1, One)
            Field (UPC1, ByteAcc, NoLock, Preserve)
            {
                LEGK,   8
            }

            Method (_INI, 0, NotSerialized)  // _INI: Initialize
            {
                If (HACK ()){}
                Else
                {
                    Local0 = LEGK /* \_SB_.PCI0.USB0.LEGK */
                    Local0 &= 0x60
                    Local0 |= 0x20
                    LEGK = Local0
                }

                GUSB ()
            }

            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (GCUC ())
                {
                    Return (0x0F)
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
            {
                Return (One)
            }

            Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
            {
                If (HACK ())
                {
                    Return (0x03)
                }
                Else
                {
                    Return (0x02)
                }
            }
        }

        Device (USB1)
        {
            Name (_ADR, 0x001D0001)  // _ADR: Address
            Name (_UID, 0x06)  // _UID: Unique ID
            Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
            {
                0x04, 
                0x03
            })
            OperationRegion (UPC1, PCI_Config, 0xC1, One)
            Field (UPC1, ByteAcc, NoLock, Preserve)
            {
                LEGK,   8
            }

            Method (_INI, 0, NotSerialized)  // _INI: Initialize
            {
                If (HACK ()){}
                Else
                {
                    Local0 = LEGK /* \_SB_.PCI0.USB1.LEGK */
                    Local0 &= 0x60
                    Local0 |= 0x20
                    LEGK = Local0
                }
            }

            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (GCUC ())
                {
                    Return (0x0F)
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
            {
                Return (One)
            }

            Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
            {
                If (HACK ())
                {
                    Return (0x03)
                }
                Else
                {
                    Return (0x02)
                }
            }
        }

        Device (USB2)
        {
            Name (_ADR, 0x001D0002)  // _ADR: Address
            Name (_UID, 0x14)  // _UID: Unique ID
            Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
            {
                0x0C, 
                0x03
            })
            OperationRegion (UPC1, PCI_Config, 0xC1, One)
            Field (UPC1, ByteAcc, NoLock, Preserve)
            {
                LEGK,   8
            }

            Method (_INI, 0, NotSerialized)  // _INI: Initialize
            {
                If (HACK ()){}
                Else
                {
                    Local0 = LEGK /* \_SB_.PCI0.USB2.LEGK */
                    Local0 &= 0x60
                    Local0 |= 0x20
                    LEGK = Local0
                }
            }

            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (GCUC ())
                {
                    Return (0x0F)
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
            {
                Return (One)
            }

            Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
            {
                If (HACK ())
                {
                    Return (0x03)
                }
                Else
                {
                    Return (0x02)
                }
            }
        }

        Device (USB3)
        {
            Name (_ADR, 0x001A0000)  // _ADR: Address
            Name (_UID, 0x15)  // _UID: Unique ID
            Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
            {
                0x0E, 
                0x03
            })
            OperationRegion (UPC1, PCI_Config, 0xC1, One)
            Field (UPC1, ByteAcc, NoLock, Preserve)
            {
                LEGK,   8
            }

            Method (_INI, 0, NotSerialized)  // _INI: Initialize
            {
                If (HACK ()){}
                Else
                {
                    Local0 = LEGK /* \_SB_.PCI0.USB3.LEGK */
                    Local0 &= 0x60
                    Local0 |= 0x20
                    LEGK = Local0
                }
            }

            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (GCUC ())
                {
                    Return (0x0F)
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
            {
                Return (One)
            }

            Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
            {
                If (HACK ())
                {
                    Return (0x03)
                }
                Else
                {
                    Return (0x02)
                }
            }
        }

        Device (USB4)
        {
            Name (_ADR, 0x001A0001)  // _ADR: Address
            Name (_UID, 0x16)  // _UID: Unique ID
            Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
            {
                0x05, 
                0x03
            })
            OperationRegion (UPC1, PCI_Config, 0xC1, One)
            Field (UPC1, ByteAcc, NoLock, Preserve)
            {
                LEGK,   8
            }

            Method (_INI, 0, NotSerialized)  // _INI: Initialize
            {
                If (HACK ()){}
                Else
                {
                    Local0 = LEGK /* \_SB_.PCI0.USB4.LEGK */
                    Local0 &= 0x60
                    Local0 |= 0x20
                    LEGK = Local0
                }
            }

            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (GCUC ())
                {
                    Return (0x0F)
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
            {
                Return (One)
            }

            Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
            {
                If (HACK ())
                {
                    Return (0x03)
                }
                Else
                {
                    Return (0x02)
                }
            }
        }

        Device (USB5)
        {
            Name (_ADR, 0x001A0002)  // _ADR: Address
            Name (_UID, 0x1A)  // _UID: Unique ID
            Name (_PRW, Package (0x02)  // _PRW: Power Resources for Wake
            {
                0x20, 
                0x03
            })
            OperationRegion (UPC1, PCI_Config, 0xC1, One)
            Field (UPC1, ByteAcc, NoLock, Preserve)
            {
                LEGK,   8
            }

            Method (_INI, 0, NotSerialized)  // _INI: Initialize
            {
                If (HACK ()){}
                Else
                {
                    Local0 = LEGK /* \_SB_.PCI0.USB5.LEGK */
                    Local0 &= 0x60
                    Local0 |= 0x20
                    LEGK = Local0
                }
            }

            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (GCUC ())
                {
                    Return (0x0F)
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_S1D, 0, NotSerialized)  // _S1D: S1 Device State
            {
                Return (One)
            }

            Method (_S3D, 0, NotSerialized)  // _S3D: S3 Device State
            {
                If (HACK ())
                {
                    Return (0x03)
                }
                Else
                {
                    Return (0x02)
                }
            }
        }
    }

    Scope (\)
    {
        Name (PICF, Zero)
        Method (_PIC, 1, NotSerialized)  // _PIC: Interrupt Model
        {
            PICF = Arg0
        }
    }

    Scope (_SB.PCI0)
    {
        Method (_PRT, 0, NotSerialized)  // _PRT: PCI Routing Table
        {
            Local0 = API0 /* \_SB_.PCI0.API0 */
            If (!PICF)
            {
                Local0 = PIC0 /* \_SB_.PCI0.PIC0 */
            }

            Return (Local0)
        }

        Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
        {
            OperationRegion (ORMF, SystemMemory, 0x000FFF6C, 0x04)
            Field (ORMF, WordAcc, NoLock, Preserve)
            {
                ORGP,   16, 
                ORND,   16
            }

            Name (MEMP, Buffer (0x014A)
            {
                /* 0000 */  0x88, 0x0D, 0x00, 0x02, 0x0C, 0x00, 0x00, 0x00,  // ........
                /* 0008 */  0x00, 0x00, 0x1F, 0x00, 0x00, 0x00, 0x80, 0x00,  // ........
                /* 0010 */  0x47, 0x01, 0xF8, 0x0C, 0xF8, 0x0C, 0x01, 0x08,  // G.......
                /* 0018 */  0x88, 0x0D, 0x00, 0x01, 0x0C, 0x03, 0x00, 0x00,  // ........
                /* 0020 */  0x00, 0x00, 0xAF, 0x03, 0x00, 0x00, 0xB0, 0x03,  // ........
                /* 0028 */  0x88, 0x0D, 0x00, 0x01, 0x0C, 0x03, 0x00, 0x00,  // ........
                /* 0030 */  0xB0, 0x03, 0xBB, 0x03, 0x00, 0x00, 0x0C, 0x00,  // ........
                /* 0038 */  0x88, 0x0D, 0x00, 0x01, 0x0C, 0x03, 0x00, 0x00,  // ........
                /* 0040 */  0xBC, 0x03, 0xBF, 0x03, 0x00, 0x00, 0x04, 0x00,  // ........
                /* 0048 */  0x88, 0x0D, 0x00, 0x01, 0x0C, 0x03, 0x00, 0x00,  // ........
                /* 0050 */  0xC0, 0x03, 0xDF, 0x03, 0x00, 0x00, 0x20, 0x00,  // ...... .
                /* 0058 */  0x88, 0x0D, 0x00, 0x01, 0x0C, 0x03, 0x00, 0x00,  // ........
                /* 0060 */  0xE0, 0x03, 0xF7, 0x0C, 0x00, 0x00, 0x18, 0x09,  // ........
                /* 0068 */  0x88, 0x0D, 0x00, 0x01, 0x00, 0x03, 0x00, 0x00,  // ........
                /* 0070 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 0078 */  0x87, 0x17, 0x00, 0x00, 0x0C, 0x03, 0x00, 0x00,  // ........
                /* 0080 */  0x00, 0x00, 0x00, 0x00, 0x0A, 0x00, 0xFF, 0xFF,  // ........
                /* 0088 */  0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 0090 */  0x02, 0x00, 0x87, 0x17, 0x00, 0x00, 0x0C, 0x03,  // ........
                /* 0098 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x0C, 0x00,  // ........
                /* 00A0 */  0xFF, 0xFF, 0x0D, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 00A8 */  0x00, 0x80, 0x01, 0x00, 0x87, 0x17, 0x00, 0x00,  // ........
                /* 00B0 */  0x0C, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 00B8 */  0x0E, 0x00, 0xFF, 0xFF, 0x0F, 0x00, 0x00, 0x00,  // ........
                /* 00C0 */  0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x87, 0x17,  // ........
                /* 00C8 */  0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 00D0 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 00D8 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 00E0 */  0x87, 0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,  // ........
                /* 00E8 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF,  // ........
                /* 00F0 */  0xFF, 0xF7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 00F8 */  0x00, 0x00, 0x87, 0x17, 0x00, 0x00, 0x00, 0x01,  // ........
                /* 0100 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x98, 0xFF,  // ........
                /* 0108 */  0xFF, 0x0F, 0x98, 0xFF, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 0110 */  0x00, 0x10, 0x00, 0x00, 0x87, 0x17, 0x00, 0x00,  // ........
                /* 0118 */  0x08, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0,  // ........
                /* 0120 */  0x97, 0xFF, 0xFF, 0xFF, 0x97, 0xFF, 0x00, 0x00,  // ........
                /* 0128 */  0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x87, 0x17,  // ...@....
                /* 0130 */  0x00, 0x00, 0x0C, 0x01, 0x00, 0x00, 0x00, 0x00,  // ........
                /* 0138 */  0x00, 0x00, 0xD2, 0xFE, 0xFF, 0xFF, 0xD9, 0xFE,  // ........
                /* 0140 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00,  // ........
                /* 0148 */  0x79, 0x00                                       // y.
            })
            CreateDWordField (MEMP, 0x9C, PMIN)
            CreateDWordField (MEMP, 0xA0, PMAX)
            CreateDWordField (MEMP, 0xA8, PLEN)
            CreateDWordField (MEMP, 0xB6, BMIN)
            CreateDWordField (MEMP, 0xC2, BLEN)
            BMIN = (ORGP << 0x04)
            BLEN = (0x00100000 - BMIN) /* \_SB_.PCI0._CRS.BMIN */
            PMIN = 0x000C0000
            PMAX = (BMIN - One)
            PLEN = (BMIN - PMIN) /* \_SB_.PCI0._CRS.PMIN */
            CreateDWordField (MEMP, 0xEA, MEMM)
            CreateDWordField (MEMP, 0xEE, MEMA)
            CreateDWordField (MEMP, 0xF6, MEML)
            MEMM = GTOM ()
            MEML = (MEMA - MEMM) /* \_SB_.PCI0._CRS.MEMM */
            MEML++
            Local0 = GMI0 ()
            Local1 = GMI1 ()
            If ((Local1 < Local0))
            {
                If ((Local1 != Zero))
                {
                    Local0 = Local1
                }
            }

            Local0--
            MEMA = Local0
            MEML = (MEMA - MEMM) /* \_SB_.PCI0._CRS.MEMM */
            MEML++
            CreateDWordField (MEMP, 0xD0, MIN1)
            CreateDWordField (MEMP, 0xD4, MAX1)
            CreateDWordField (MEMP, 0xDC, LEN1)
            MAX1 = GMX0 ()
            MIN1 = GMI0 ()
            LEN1 = (MAX1 - MIN1) /* \_SB_.PCI0._CRS.MIN1 */
            LEN1++
            CreateWordField (MEMP, 0x70, IR1N)
            CreateWordField (MEMP, 0x72, IR1X)
            CreateWordField (MEMP, 0x76, IR1L)
            IR1N = 0x0D00
            IR1X = GIX0 ()
            IR1L = (IR1X - IR1N) /* \_SB_.PCI0._CRS.IR1N */
            IR1L++
            Local0 = CMRD (0x74)
            If ((Local0 > 0x1F))
            {
                CreateWordField (MEMP, 0x30, VG1N)
                CreateWordField (MEMP, 0x32, VG1X)
                CreateWordField (MEMP, 0x36, VG1L)
                CreateWordField (MEMP, 0x50, VG2N)
                CreateWordField (MEMP, 0x52, VG2X)
                CreateWordField (MEMP, 0x56, VG2L)
                CreateWordField (MEMP, 0x82, VGMN)
                CreateWordField (MEMP, 0x86, VGMX)
                CreateWordField (MEMP, 0x8E, VGML)
                VG1N = Zero
                VG1X = Zero
                VG1L = Zero
                VG2N = Zero
                VG2X = Zero
                VG2L = Zero
                VGMN = Zero
                VGMX = Zero
                VGML = Zero
            }

            CreateDWordField (MEMP, 0x0104, UMIN)
            CreateDWordField (MEMP, 0x0108, UMAX)
            CreateDWordField (MEMP, 0x0110, ULEN)
            If (GCUC ()){}
            Else
            {
                UMIN = Zero
                UMAX = Zero
                ULEN = Zero
            }

            Return (MEMP) /* \_SB_.PCI0._CRS.MEMP */
        }
    }

    Scope (_SB.PCI0.ISA)
    {
        Device (DMA)
        {
            Name (_HID, EisaId ("PNP0200") /* PC-class DMA Controller */)  // _HID: Hardware ID
            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (DMAB, Buffer (0x1D)
                {
                    /* 0000 */  0x47, 0x01, 0x80, 0x00, 0x80, 0x00, 0x01, 0x20,  // G...... 
                    /* 0008 */  0x47, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x20,  // G...... 
                    /* 0010 */  0x47, 0x01, 0xC0, 0x00, 0xC0, 0x00, 0x01, 0x20,  // G...... 
                    /* 0018 */  0x2A, 0x10, 0x12, 0x79, 0x00                     // *..y.
                })
                Return (DMAB) /* \_SB_.PCI0.ISA_.DMA_._CRS.DMAB */
            }
        }
    }

    Scope (_SB.PCI0.ISA)
    {
        Device (FPU)
        {
            Name (_HID, EisaId ("PNP0C04") /* x87-compatible Floating Point Processing Unit */)  // _HID: Hardware ID
            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (FPUB, Buffer (0x0D)
                {
                    /* 0000 */  0x47, 0x01, 0xF0, 0x00, 0xF0, 0x00, 0x01, 0x10,  // G.......
                    /* 0008 */  0x22, 0x00, 0x20, 0x79, 0x00                     // ". y.
                })
                Return (FPUB) /* \_SB_.PCI0.ISA_.FPU_._CRS.FPUB */
            }
        }
    }

    Scope (_SB.PCI0.ISA)
    {
        Device (PIC)
        {
            Name (_HID, EisaId ("PNP0000") /* 8259-compatible Programmable Interrupt Controller */)  // _HID: Hardware ID
            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PICB, Buffer (0x1D)
                {
                    /* 0000 */  0x47, 0x01, 0x20, 0x00, 0x20, 0x00, 0x01, 0x20,  // G. . .. 
                    /* 0008 */  0x47, 0x01, 0xA0, 0x00, 0xA0, 0x00, 0x01, 0x20,  // G...... 
                    /* 0010 */  0x47, 0x01, 0xD0, 0x04, 0xD0, 0x04, 0x01, 0x02,  // G.......
                    /* 0018 */  0x22, 0x04, 0x00, 0x79, 0x00                     // "..y.
                })
                Return (PICB) /* \_SB_.PCI0.ISA_.PIC_._CRS.PICB */
            }
        }
    }

    Scope (_SB.PCI0.ISA)
    {
        Device (SPK)
        {
            Name (_HID, EisaId ("PNP0800") /* Microsoft Sound System Compatible Device */)  // _HID: Hardware ID
            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (SPKB, Buffer (0x0A)
                {
                    /* 0000 */  0x47, 0x01, 0x61, 0x00, 0x61, 0x00, 0x01, 0x01,  // G.a.a...
                    /* 0008 */  0x79, 0x00                                       // y.
                })
                Return (SPKB) /* \_SB_.PCI0.ISA_.SPK_._CRS.SPKB */
            }
        }
    }

    Scope (_SB.PCI0.ISA)
    {
        Device (RTC)
        {
            Name (_HID, EisaId ("PNP0B00") /* AT Real-Time Clock */)  // _HID: Hardware ID
            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (RTCB, Buffer (0x0D)
                {
                    /* 0000 */  0x47, 0x01, 0x70, 0x00, 0x70, 0x00, 0x01, 0x10,  // G.p.p...
                    /* 0008 */  0x22, 0x00, 0x01, 0x79, 0x00                     // "..y.
                })
                Return (RTCB) /* \_SB_.PCI0.ISA_.RTC_._CRS.RTCB */
            }
        }
    }

    Scope (_SB.PCI0.ISA)
    {
        Device (TMR)
        {
            Name (_HID, EisaId ("PNP0100") /* PC-class System Timer */)  // _HID: Hardware ID
            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (TMRB, Buffer (0x0D)
                {
                    /* 0000 */  0x47, 0x01, 0x40, 0x00, 0x40, 0x00, 0x01, 0x20,  // G.@.@.. 
                    /* 0008 */  0x22, 0x01, 0x00, 0x79, 0x00                     // "..y.
                })
                Return (TMRB) /* \_SB_.PCI0.ISA_.TMR_._CRS.TMRB */
            }
        }
    }

    Scope (_SB)
    {
        Field (PCI0.ISA.P40C, ByteAcc, NoLock, Preserve)
        {
            PRQ0,   8, 
            PRQ1,   8, 
            PRQ2,   8, 
            PRQ3,   8
        }

        Field (PCI0.ISA.P41C, ByteAcc, NoLock, Preserve)
        {
            PRQ4,   8, 
            PRQ5,   8, 
            PRQ6,   8, 
            PRQ7,   8
        }

        Device (LNKA)
        {
            Name (_HID, EisaId ("PNP0C0F") /* PCI Interrupt Link Device */)  // _HID: Hardware ID
            Name (_UID, 0x0C)  // _UID: Unique ID
            Name (_PRS, Buffer (0x06)  // _PRS: Possible Resource Settings
            {
                 0x23, 0xF8, 0x9E, 0x18, 0x79, 0x00               // #...y.
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Local0 = 0x0B
                If (Local1 = (0x80 & PRQ0) /* \_SB_.PRQ0 */)
                {
                    Local0 = 0x09
                }

                Return (Local0)
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                PRQ0 |= 0x80
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PRR0, Buffer (0x06)
                {
                     0x23, 0x10, 0x00, 0x18, 0x79, 0x00               // #...y.
                })
                CreateWordField (PRR0, One, IQR)
                Local0 = PRQ0 /* \_SB_.PRQ0 */
                If ((Local0 >= 0x80))
                {
                    IQR = Zero
                }
                Else
                {
                    IQR = (One << Local0)
                }

                Return (PRR0) /* \_SB_.LNKA._CRS.PRR0 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateWordField (Arg0, One, IQR)
                FindSetRightBit (IQR, Local0)
                Local0--
                PRQ0 = Local0
            }
        }

        Device (LNKB)
        {
            Name (_HID, EisaId ("PNP0C0F") /* PCI Interrupt Link Device */)  // _HID: Hardware ID
            Name (_UID, 0x0D)  // _UID: Unique ID
            Name (_PRS, Buffer (0x06)  // _PRS: Possible Resource Settings
            {
                 0x23, 0xF8, 0x9E, 0x18, 0x79, 0x00               // #...y.
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Local0 = 0x0B
                If (Local1 = (0x80 & PRQ1) /* \_SB_.PRQ1 */)
                {
                    Local0 = 0x09
                }

                Return (Local0)
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                PRQ1 |= 0x80
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PRR1, Buffer (0x06)
                {
                     0x23, 0x10, 0x00, 0x18, 0x79, 0x00               // #...y.
                })
                CreateWordField (PRR1, One, IQR)
                Local0 = PRQ1 /* \_SB_.PRQ1 */
                If ((Local0 >= 0x80))
                {
                    IQR = Zero
                }
                Else
                {
                    IQR = (One << Local0)
                }

                Return (PRR1) /* \_SB_.LNKB._CRS.PRR1 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateWordField (Arg0, One, IQR)
                FindSetRightBit (IQR, Local0)
                Local0--
                PRQ1 = Local0
            }
        }

        Device (LNKC)
        {
            Name (_HID, EisaId ("PNP0C0F") /* PCI Interrupt Link Device */)  // _HID: Hardware ID
            Name (_UID, 0x0E)  // _UID: Unique ID
            Name (_PRS, Buffer (0x06)  // _PRS: Possible Resource Settings
            {
                 0x23, 0xF8, 0x9E, 0x18, 0x79, 0x00               // #...y.
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Local0 = 0x0B
                If (Local1 = (0x80 & PRQ2) /* \_SB_.PRQ2 */)
                {
                    Local0 = 0x09
                }

                Return (Local0)
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                PRQ2 |= 0x80
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PRR2, Buffer (0x06)
                {
                     0x23, 0x10, 0x00, 0x18, 0x79, 0x00               // #...y.
                })
                CreateWordField (PRR2, One, IQR)
                Local0 = PRQ2 /* \_SB_.PRQ2 */
                If ((Local0 >= 0x80))
                {
                    IQR = Zero
                }
                Else
                {
                    IQR = (One << Local0)
                }

                Return (PRR2) /* \_SB_.LNKC._CRS.PRR2 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateWordField (Arg0, One, IQR)
                FindSetRightBit (IQR, Local0)
                Local0--
                PRQ2 = Local0
            }
        }

        Device (LNKD)
        {
            Name (_HID, EisaId ("PNP0C0F") /* PCI Interrupt Link Device */)  // _HID: Hardware ID
            Name (_UID, 0x0F)  // _UID: Unique ID
            Name (_PRS, Buffer (0x06)  // _PRS: Possible Resource Settings
            {
                 0x23, 0xF8, 0x9E, 0x18, 0x79, 0x00               // #...y.
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Local0 = 0x0B
                If (Local1 = (0x80 & PRQ3) /* \_SB_.PRQ3 */)
                {
                    Local0 = 0x09
                }

                Return (Local0)
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                PRQ3 |= 0x80
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PRR3, Buffer (0x06)
                {
                     0x23, 0x10, 0x00, 0x18, 0x79, 0x00               // #...y.
                })
                CreateWordField (PRR3, One, IQR)
                Local0 = PRQ3 /* \_SB_.PRQ3 */
                If ((Local0 >= 0x80))
                {
                    IQR = Zero
                }
                Else
                {
                    IQR = (One << Local0)
                }

                Return (PRR3) /* \_SB_.LNKD._CRS.PRR3 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateWordField (Arg0, One, IQR)
                FindSetRightBit (IQR, Local0)
                Local0--
                PRQ3 = Local0
            }
        }

        Device (LNKE)
        {
            Name (_HID, EisaId ("PNP0C0F") /* PCI Interrupt Link Device */)  // _HID: Hardware ID
            Name (_UID, 0x10)  // _UID: Unique ID
            Name (_PRS, Buffer (0x06)  // _PRS: Possible Resource Settings
            {
                 0x23, 0xF8, 0x9E, 0x18, 0x79, 0x00               // #...y.
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Local0 = 0x0B
                If (Local1 = (0x80 & PRQ4) /* \_SB_.PRQ4 */)
                {
                    Local0 = 0x09
                }

                Return (Local0)
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                PRQ4 |= 0x80
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PRR4, Buffer (0x06)
                {
                     0x23, 0x10, 0x00, 0x18, 0x79, 0x00               // #...y.
                })
                CreateWordField (PRR4, One, IQR)
                Local0 = PRQ4 /* \_SB_.PRQ4 */
                If ((Local0 >= 0x80))
                {
                    IQR = Zero
                }
                Else
                {
                    IQR = (One << Local0)
                }

                Return (PRR4) /* \_SB_.LNKE._CRS.PRR4 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateWordField (Arg0, One, IQR)
                FindSetRightBit (IQR, Local0)
                Local0--
                PRQ4 = Local0
            }
        }

        Device (LNKF)
        {
            Name (_HID, EisaId ("PNP0C0F") /* PCI Interrupt Link Device */)  // _HID: Hardware ID
            Name (_UID, 0x11)  // _UID: Unique ID
            Name (_PRS, Buffer (0x06)  // _PRS: Possible Resource Settings
            {
                 0x23, 0xF8, 0x9E, 0x18, 0x79, 0x00               // #...y.
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Local0 = 0x0B
                If (Local1 = (0x80 & PRQ5) /* \_SB_.PRQ5 */)
                {
                    Local0 = 0x09
                }

                Return (Local0)
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                PRQ5 |= 0x80
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PRR5, Buffer (0x06)
                {
                     0x23, 0x10, 0x00, 0x18, 0x79, 0x00               // #...y.
                })
                CreateWordField (PRR5, One, IQR)
                Local0 = PRQ5 /* \_SB_.PRQ5 */
                If ((Local0 >= 0x80))
                {
                    IQR = Zero
                }
                Else
                {
                    IQR = (One << Local0)
                }

                Return (PRR5) /* \_SB_.LNKF._CRS.PRR5 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateWordField (Arg0, One, IQR)
                FindSetRightBit (IQR, Local0)
                Local0--
                PRQ5 = Local0
            }
        }

        Device (LNKG)
        {
            Name (_HID, EisaId ("PNP0C0F") /* PCI Interrupt Link Device */)  // _HID: Hardware ID
            Name (_UID, 0x12)  // _UID: Unique ID
            Name (_PRS, Buffer (0x06)  // _PRS: Possible Resource Settings
            {
                 0x23, 0xF8, 0x9E, 0x18, 0x79, 0x00               // #...y.
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Local0 = 0x0B
                If (Local1 = (0x80 & PRQ6) /* \_SB_.PRQ6 */)
                {
                    Local0 = 0x09
                }

                Return (Local0)
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                PRQ6 |= 0x80
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PRR6, Buffer (0x06)
                {
                     0x23, 0x10, 0x00, 0x18, 0x79, 0x00               // #...y.
                })
                CreateWordField (PRR6, One, IQR)
                Local0 = PRQ6 /* \_SB_.PRQ6 */
                If ((Local0 >= 0x80))
                {
                    IQR = Zero
                }
                Else
                {
                    IQR = (One << Local0)
                }

                Return (PRR6) /* \_SB_.LNKG._CRS.PRR6 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateWordField (Arg0, One, IQR)
                FindSetRightBit (IQR, Local0)
                Local0--
                PRQ6 = Local0
            }
        }

        Device (LNKH)
        {
            Name (_HID, EisaId ("PNP0C0F") /* PCI Interrupt Link Device */)  // _HID: Hardware ID
            Name (_UID, 0x13)  // _UID: Unique ID
            Name (_PRS, Buffer (0x06)  // _PRS: Possible Resource Settings
            {
                 0x23, 0xF8, 0x9E, 0x18, 0x79, 0x00               // #...y.
            })
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Local0 = 0x0B
                If (Local1 = (0x80 & PRQ7) /* \_SB_.PRQ7 */)
                {
                    Local0 = 0x09
                }

                Return (Local0)
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                PRQ7 |= 0x80
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PRR7, Buffer (0x06)
                {
                     0x23, 0x10, 0x00, 0x18, 0x79, 0x00               // #...y.
                })
                CreateWordField (PRR7, One, IQR)
                Local0 = PRQ7 /* \_SB_.PRQ7 */
                If ((Local0 >= 0x80))
                {
                    IQR = Zero
                }
                Else
                {
                    IQR = (One << Local0)
                }

                Return (PRR7) /* \_SB_.LNKH._CRS.PRR7 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateWordField (Arg0, One, IQR)
                FindSetRightBit (IQR, Local0)
                Local0--
                PRQ7 = Local0
            }
        }
    }

    Scope (_SB)
    {
        Device (HPET)
        {
            Name (_HID, EisaId ("PNP0103") /* HPET System Timer */)  // _HID: Hardware ID
            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (HBAB, Buffer (0x0E)
                {
                    /* 0000 */  0x86, 0x09, 0x00, 0x00, 0x00, 0x00, 0xD0, 0xFE,  // ........
                    /* 0008 */  0x00, 0x04, 0x00, 0x00, 0x79, 0x00               // ....y.
                })
                Return (HBAB) /* \_SB_.HPET._CRS.HBAB */
            }
        }
    }

    Scope (\)
    {
        OperationRegion (WENX, SystemIO, 0x0C0A, 0x06)
        Field (WENX, ByteAcc, NoLock, Preserve)
        {
            WEN1,   8, 
            WEN2,   8, 
            WEN3,   8, 
            WEN4,   8, 
            WEN5,   8, 
            WEN6,   8
        }

        OperationRegion (WSTX, SystemIO, 0x0C00, 0x0A)
        Field (WSTX, ByteAcc, NoLock, Preserve)
        {
            WST0,   8, 
            PMEJ,   8, 
            PENA,   8, 
            PENJ,   8, 
            WST1,   8, 
            WST2,   8, 
            WST3,   8, 
            WST4,   8, 
            WST5,   8, 
            WST6,   8
        }

        OperationRegion (SGPX, SystemIO, 0x0C4B, 0x06)
        Field (SGPX, ByteAcc, NoLock, Preserve)
        {
            SGP1,   8, 
            SGP2,   8, 
            SGP3,   8, 
            SGP4,   8, 
            SGP5,   8, 
            SGP6,   8
        }

        OperationRegion (LEDX, SystemIO, 0x0C5D, 0x02)
        Field (LEDX, ByteAcc, NoLock, Preserve)
        {
            LED1,   8, 
            LED2,   8
        }

        Method (PSKM, 1, NotSerialized)
        {
            If (((Arg0 == 0x03) | (Arg0 == One)))
            {
                SIOI = 0x55
                SIOI = 0x07
                SIOD = 0x07
                SIOI = 0xF0
                Local0 = SIOD /* \SIOD */
                SIOD = (Local0 | 0x60)
                SIOI = 0xAA
                Local0 = WST1 /* \WST1 */
                WST1 = (Local0 & 0x18)
                Local0 = GSTS /* \GSTS */
                GSTS = (Local0 & One)
                Local0 = WEN1 /* \WEN1 */
                WEN1 = (Local0 | 0x18)
            }
        }

        Method (GPKM, 0, NotSerialized)
        {
            Local0 = WEN1 /* \WEN1 */
            WEN1 = (Local0 & 0xE7)
            Local0 = WST1 /* \WST1 */
            WST1 = (Local0 & 0x18)
            Local0 = GSTS /* \GSTS */
            GSTS = (Local0 & One)
        }
    }

    Scope (_SB.PCI0.ISA)
    {
        OperationRegion (NSIO, SystemIO, 0x2E, 0x02)
        Field (NSIO, ByteAcc, NoLock, Preserve)
        {
            INDX,   8, 
            DATA,   8
        }

        IndexField (INDX, DATA, ByteAcc, NoLock, Preserve)
        {
            Offset (0x02), 
            CFG,    8, 
            Offset (0x07), 
            LDN,    8, 
            Offset (0x20), 
            SIID,   8, 
            Offset (0x30), 
            ACTR,   8, 
            Offset (0x60), 
            IOAH,   8, 
            IOAL,   8, 
            Offset (0x70), 
            INTR,   8, 
            Offset (0x74), 
            DMCH,   8, 
            Offset (0xF0), 
            OPT1,   8, 
            OPT2,   8, 
            OPT3,   8
        }

        OperationRegion (COM, PCI_Config, 0x80, One)
        Field (COM, ByteAcc, NoLock, Preserve)
        {
            NSCA,   3, 
                ,   1, 
            NSCB,   3, 
            Offset (0x01)
        }

        OperationRegion (FDPA, PCI_Config, 0x81, One)
        Field (FDPA, ByteAcc, NoLock, Preserve)
        {
            LPTO,   2, 
                ,   2, 
            FDDC,   1, 
            Offset (0x01)
        }

        Mutex (MTX, 0x01)
        Method (SIOD, 1, NotSerialized)
        {
            CSIO (0x55)
            LDN = Arg0
            CSIO (0xAA)
        }

        Method (CSIO, 1, NotSerialized)
        {
            INDX = Arg0
        }

        Device (FDC)
        {
            Name (_HID, EisaId ("PNP0700"))  // _HID: Hardware ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Name (RET, Zero)
                Acquire (MTX, 0xFFFF)
                SIOD (Zero)
                If (GCFD ())
                {
                    CSIO (0x55)
                    If (ACTR)
                    {
                        CSIO (0xAA)
                        RET = 0x0F
                    }
                    Else
                    {
                        CSIO (0xAA)
                        RET = 0x0D
                    }
                }
                Else
                {
                    CSIO (0xAA)
                    RET = Zero
                }

                Release (MTX)
                Return (RET) /* \_SB_.PCI0.ISA_.FDC_._STA.RET_ */
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                Acquire (MTX, 0xFFFF)
                SIOD (Zero)
                CSIO (0x55)
                INTR = Zero
                ACTR = Zero
                CSIO (0xAA)
                Release (MTX)
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (FDB0, Buffer (0x18)
                {
                    /* 0000 */  0x47, 0x01, 0xF0, 0x03, 0xF0, 0x03, 0x08, 0x06,  // G.......
                    /* 0008 */  0x47, 0x01, 0xF7, 0x03, 0xF7, 0x03, 0x01, 0x01,  // G.......
                    /* 0010 */  0x22, 0x40, 0x00, 0x2A, 0x04, 0x08, 0x79, 0x00   // "@.*..y.
                })
                CreateByteField (FDB0, 0x02, IOL0)
                CreateByteField (FDB0, 0x03, IOH0)
                CreateByteField (FDB0, 0x04, IOL1)
                CreateByteField (FDB0, 0x05, IOH1)
                CreateByteField (FDB0, 0x0A, I2L0)
                CreateByteField (FDB0, 0x0B, I2H0)
                CreateByteField (FDB0, 0x0C, I2L1)
                CreateByteField (FDB0, 0x0D, I2H1)
                CreateWordField (FDB0, 0x11, IQR)
                CreateByteField (FDB0, 0x14, DAM)
                Acquire (MTX, 0xFFFF)
                SIOD (Zero)
                CSIO (0x55)
                IOH0 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                IOH1 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                IOL0 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                IOL1 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                I2H0 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                I2H1 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                I2L0 = (IOAL + 0x07)
                I2L1 = (IOAL + 0x07)
                IQR = (One << INTR) /* \_SB_.PCI0.ISA_.INTR */
                DAM = (One << DMCH) /* \_SB_.PCI0.ISA_.DMCH */
                CSIO (0xAA)
                Release (MTX)
                Return (FDB0) /* \_SB_.PCI0.ISA_.FDC_._CRS.FDB0 */
            }

            Method (_PRS, 0, NotSerialized)  // _PRS: Possible Resource Settings
            {
                Name (FDB1, Buffer (0x48)
                {
                    /* 0000 */  0x30, 0x47, 0x01, 0xF0, 0x03, 0xF0, 0x03, 0x08,  // 0G......
                    /* 0008 */  0x06, 0x47, 0x01, 0xF7, 0x03, 0xF7, 0x03, 0x01,  // .G......
                    /* 0010 */  0x01, 0x22, 0x40, 0x00, 0x2A, 0x04, 0x08, 0x30,  // ."@.*..0
                    /* 0018 */  0x47, 0x01, 0xF0, 0x03, 0xF0, 0x03, 0x08, 0x06,  // G.......
                    /* 0020 */  0x47, 0x01, 0xF7, 0x03, 0xF7, 0x03, 0x01, 0x01,  // G.......
                    /* 0028 */  0x22, 0xF8, 0x10, 0x2A, 0x0E, 0x08, 0x30, 0x47,  // "..*..0G
                    /* 0030 */  0x01, 0x70, 0x03, 0x70, 0x03, 0x08, 0x06, 0x47,  // .p.p...G
                    /* 0038 */  0x01, 0x77, 0x03, 0x77, 0x03, 0x01, 0x01, 0x22,  // .w.w..."
                    /* 0040 */  0xF8, 0x10, 0x2A, 0x0E, 0x08, 0x38, 0x79, 0x00   // ..*..8y.
                })
                Return (FDB1) /* \_SB_.PCI0.ISA_.FDC_._PRS.FDB1 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateByteField (Arg0, 0x02, IOLO)
                CreateByteField (Arg0, 0x03, IOHI)
                CreateWordField (Arg0, 0x11, IQR)
                CreateByteField (Arg0, 0x14, DAM)
                Acquire (MTX, 0xFFFF)
                SIOD (Zero)
                CSIO (0x55)
                IOAL = IOLO /* \_SB_.PCI0.ISA_.FDC_._SRS.IOLO */
                IOAH = IOHI /* \_SB_.PCI0.ISA_.FDC_._SRS.IOHI */
                CSIO (0xAA)
                If ((IOLO == 0x70))
                {
                    FDDC = One
                }

                If ((IOLO == 0xF0))
                {
                    FDDC = Zero
                }

                CSIO (0x55)
                FindSetRightBit (IQR, Local0)
                INTR = (Local0 - One)
                FindSetRightBit (DAM, Local0)
                DMCH = (Local0 - One)
                ACTR = One
                CSIO (0xAA)
                Release (MTX)
            }
        }

        Device (KBD)
        {
            Name (_HID, EisaId ("PNP0303") /* IBM Enhanced Keyboard (101/102-key, PS/2 Mouse) */)  // _HID: Hardware ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Name (RET, Zero)
                RET = Zero
                If (GCKB ())
                {
                    RET = 0x0F
                }

                Return (RET) /* \_SB_.PCI0.ISA_.KBD_._STA.RET_ */
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (KBDB, Buffer (0x15)
                {
                    /* 0000 */  0x47, 0x01, 0x60, 0x00, 0x60, 0x00, 0x01, 0x01,  // G.`.`...
                    /* 0008 */  0x47, 0x01, 0x64, 0x00, 0x64, 0x00, 0x01, 0x01,  // G.d.d...
                    /* 0010 */  0x22, 0x02, 0x00, 0x79, 0x00                     // "..y.
                })
                Return (KBDB) /* \_SB_.PCI0.ISA_.KBD_._CRS.KBDB */
            }
        }

        Device (MOU)
        {
            Name (_HID, EisaId ("PNP0F13") /* PS/2 Mouse */)  // _HID: Hardware ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Name (RET, Zero)
                RET = Zero
                If (GCON ())
                {
                    If (GCMS ())
                    {
                        RET = 0x0F
                    }
                }

                Return (RET) /* \_SB_.PCI0.ISA_.MOU_._STA.RET_ */
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (MOUB, Buffer (0x05)
                {
                     0x22, 0x00, 0x10, 0x79, 0x00                     // "..y.
                })
                Name (MOKB, Buffer (0x15)
                {
                    /* 0000 */  0x47, 0x01, 0x60, 0x00, 0x60, 0x00, 0x01, 0x01,  // G.`.`...
                    /* 0008 */  0x47, 0x01, 0x64, 0x00, 0x64, 0x00, 0x01, 0x01,  // G.d.d...
                    /* 0010 */  0x22, 0x00, 0x10, 0x79, 0x00                     // "..y.
                })
                If (GCKB ())
                {
                    Return (MOUB) /* \_SB_.PCI0.ISA_.MOU_._CRS.MOUB */
                }
                Else
                {
                    Return (MOKB) /* \_SB_.PCI0.ISA_.MOU_._CRS.MOKB */
                }
            }
        }

        Device (PRT)
        {
            Name (_HID, EisaId ("PNP0401") /* ECP Parallel Port */)  // _HID: Hardware ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Name (RET, Zero)
                Acquire (MTX, 0xFFFF)
                SIOD (0x03)
                If (GCPP ())
                {
                    CSIO (0x55)
                    If (ACTR)
                    {
                        CSIO (0xAA)
                        RET = 0x0F
                    }
                    Else
                    {
                        CSIO (0xAA)
                        RET = 0x0D
                    }
                }
                Else
                {
                    CSIO (0xAA)
                    RET = Zero
                }

                Release (MTX)
                Return (RET) /* \_SB_.PCI0.ISA_.PRT_._STA.RET_ */
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                Acquire (MTX, 0xFFFF)
                SIOD (0x03)
                CSIO (0x55)
                INTR = Zero
                DMCH = 0x04
                ACTR = Zero
                CSIO (0xAA)
                Release (MTX)
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (PTB0, Buffer (0x18)
                {
                    /* 0000 */  0x47, 0x01, 0x78, 0x03, 0x78, 0x03, 0x08, 0x08,  // G.x.x...
                    /* 0008 */  0x47, 0x01, 0x78, 0x07, 0x78, 0x07, 0x08, 0x08,  // G.x.x...
                    /* 0010 */  0x22, 0x80, 0x00, 0x2A, 0x00, 0x08, 0x79, 0x00   // "..*..y.
                })
                CreateByteField (PTB0, 0x02, IOL0)
                CreateByteField (PTB0, 0x03, IOH0)
                CreateByteField (PTB0, 0x04, IOL1)
                CreateByteField (PTB0, 0x05, IOH1)
                CreateByteField (PTB0, 0x06, LALN)
                CreateByteField (PTB0, 0x07, LLEN)
                CreateByteField (PTB0, 0x0A, I2L0)
                CreateByteField (PTB0, 0x0B, I2H0)
                CreateByteField (PTB0, 0x0C, I2L1)
                CreateByteField (PTB0, 0x0D, I2H1)
                CreateByteField (PTB0, 0x0E, HALN)
                CreateByteField (PTB0, 0x0F, HLEN)
                CreateWordField (PTB0, 0x11, IQR)
                CreateByteField (PTB0, 0x14, DAM)
                Acquire (MTX, 0xFFFF)
                SIOD (0x03)
                CSIO (0x55)
                IOH0 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                IOH1 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                IOL0 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                IOL1 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                I2H0 = (IOAH + 0x04)
                I2H1 = (IOAH + 0x04)
                I2L0 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                I2L1 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                IQR = (One << INTR) /* \_SB_.PCI0.ISA_.INTR */
                DAM = (One << DMCH) /* \_SB_.PCI0.ISA_.DMCH */
                If ((IOL0 == 0xBC))
                {
                    LALN = 0x04
                    LLEN = 0x04
                    HALN = 0x04
                    HLEN = 0x04
                }

                If ((DMCH == 0x04))
                {
                    DAM = Zero
                }

                If ((INTR == Zero))
                {
                    IQR = Zero
                }

                CSIO (0xAA)
                Release (MTX)
                Return (PTB0) /* \_SB_.PCI0.ISA_.PRT_._CRS.PTB0 */
            }

            Method (_PRS, 0, NotSerialized)  // _PRS: Possible Resource Settings
            {
                Name (PTB1, Buffer (0xE9)
                {
                    /* 0000 */  0x30, 0x47, 0x01, 0x78, 0x03, 0x78, 0x03, 0x08,  // 0G.x.x..
                    /* 0008 */  0x08, 0x47, 0x01, 0x78, 0x07, 0x78, 0x07, 0x08,  // .G.x.x..
                    /* 0010 */  0x08, 0x22, 0x80, 0x00, 0x2A, 0x00, 0x08, 0x30,  // ."..*..0
                    /* 0018 */  0x47, 0x01, 0x78, 0x02, 0x78, 0x02, 0x08, 0x08,  // G.x.x...
                    /* 0020 */  0x47, 0x01, 0x78, 0x06, 0x78, 0x06, 0x08, 0x08,  // G.x.x...
                    /* 0028 */  0x22, 0x20, 0x00, 0x2A, 0x00, 0x08, 0x30, 0x47,  // " .*..0G
                    /* 0030 */  0x01, 0x78, 0x03, 0x78, 0x03, 0x08, 0x08, 0x47,  // .x.x...G
                    /* 0038 */  0x01, 0x78, 0x07, 0x78, 0x07, 0x08, 0x08, 0x22,  // .x.x..."
                    /* 0040 */  0xF8, 0x10, 0x2A, 0x00, 0x08, 0x30, 0x47, 0x01,  // ..*..0G.
                    /* 0048 */  0x78, 0x03, 0x78, 0x03, 0x08, 0x08, 0x47, 0x01,  // x.x...G.
                    /* 0050 */  0x78, 0x07, 0x78, 0x07, 0x08, 0x08, 0x22, 0xF8,  // x.x...".
                    /* 0058 */  0x10, 0x2A, 0x0E, 0x08, 0x30, 0x47, 0x01, 0x78,  // .*..0G.x
                    /* 0060 */  0x02, 0x78, 0x02, 0x08, 0x08, 0x47, 0x01, 0x78,  // .x...G.x
                    /* 0068 */  0x06, 0x78, 0x06, 0x08, 0x08, 0x22, 0xF8, 0x10,  // .x..."..
                    /* 0070 */  0x2A, 0x00, 0x08, 0x30, 0x47, 0x01, 0x78, 0x02,  // *..0G.x.
                    /* 0078 */  0x78, 0x02, 0x08, 0x08, 0x47, 0x01, 0x78, 0x06,  // x...G.x.
                    /* 0080 */  0x78, 0x06, 0x08, 0x08, 0x22, 0xF8, 0x10, 0x2A,  // x..."..*
                    /* 0088 */  0x0E, 0x08, 0x30, 0x47, 0x01, 0x78, 0x03, 0x78,  // ..0G.x.x
                    /* 0090 */  0x03, 0x08, 0x08, 0x47, 0x01, 0x78, 0x07, 0x78,  // ...G.x.x
                    /* 0098 */  0x07, 0x08, 0x08, 0x22, 0x00, 0x00, 0x2A, 0x00,  // ..."..*.
                    /* 00A0 */  0x08, 0x30, 0x47, 0x01, 0x78, 0x02, 0x78, 0x02,  // .0G.x.x.
                    /* 00A8 */  0x08, 0x08, 0x47, 0x01, 0x78, 0x06, 0x78, 0x06,  // ..G.x.x.
                    /* 00B0 */  0x08, 0x08, 0x22, 0x00, 0x00, 0x2A, 0x00, 0x08,  // .."..*..
                    /* 00B8 */  0x30, 0x47, 0x01, 0xBC, 0x03, 0xBC, 0x03, 0x04,  // 0G......
                    /* 00C0 */  0x04, 0x47, 0x01, 0xBC, 0x07, 0xBC, 0x07, 0x04,  // .G......
                    /* 00C8 */  0x04, 0x22, 0x00, 0x00, 0x2A, 0x00, 0x08, 0x30,  // ."..*..0
                    /* 00D0 */  0x47, 0x01, 0xBC, 0x03, 0xBC, 0x03, 0x04, 0x04,  // G.......
                    /* 00D8 */  0x47, 0x01, 0xBC, 0x07, 0xBC, 0x07, 0x04, 0x04,  // G.......
                    /* 00E0 */  0x22, 0x80, 0x00, 0x2A, 0x00, 0x08, 0x38, 0x79,  // "..*..8y
                    /* 00E8 */  0x00                                             // .
                })
                Return (PTB1) /* \_SB_.PCI0.ISA_.PRT_._PRS.PTB1 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateByteField (Arg0, 0x02, IOLO)
                CreateByteField (Arg0, 0x03, IOHI)
                CreateWordField (Arg0, 0x11, IQR)
                CreateByteField (Arg0, 0x14, DAM)
                Acquire (MTX, 0xFFFF)
                SIOD (0x03)
                CSIO (0x55)
                IOAL = IOLO /* \_SB_.PCI0.ISA_.PRT_._SRS.IOLO */
                IOAH = IOHI /* \_SB_.PCI0.ISA_.PRT_._SRS.IOHI */
                If ((IOLO == 0xBC))
                {
                    LPTO = 0x02
                }

                If ((IOLO == 0x78))
                {
                    If ((IOHI == 0x02))
                    {
                        LPTO = One
                    }

                    If ((IOHI == 0x03))
                    {
                        LPTO = Zero
                    }
                }

                If ((IQR == Zero))
                {
                    INTR = Zero
                }
                Else
                {
                    FindSetRightBit (IQR, Local0)
                    INTR = (Local0 - One)
                }

                If ((DAM == Zero))
                {
                    DMCH = 0x04
                }
                Else
                {
                    FindSetRightBit (DAM, Local0)
                    DMCH = (Local0 - One)
                }

                ACTR = One
                CSIO (0xAA)
                Release (MTX)
            }
        }

        Device (COMA)
        {
            Name (_HID, EisaId ("PNP0501") /* 16550A-compatible COM Serial Port */)  // _HID: Hardware ID
            Name (_UID, One)  // _UID: Unique ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Name (RET, Zero)
                Acquire (MTX, 0xFFFF)
                SIOD (0x04)
                If (GCS1 ())
                {
                    CSIO (0x55)
                    If (ACTR)
                    {
                        CSIO (0xAA)
                        RET = 0x0F
                    }
                    Else
                    {
                        CSIO (0xAA)
                        RET = 0x0D
                    }
                }
                Else
                {
                    CSIO (0xAA)
                    RET = Zero
                }

                Release (MTX)
                Return (RET) /* \_SB_.PCI0.ISA_.COMA._STA.RET_ */
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                Acquire (MTX, 0xFFFF)
                SIOD (0x04)
                CSIO (0x55)
                INTR = Zero
                ACTR = Zero
                CSIO (0xAA)
                Release (MTX)
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (CMA0, Buffer (0x0D)
                {
                    /* 0000 */  0x47, 0x01, 0xF8, 0x03, 0xF8, 0x03, 0x08, 0x08,  // G.......
                    /* 0008 */  0x22, 0x10, 0x00, 0x79, 0x00                     // "..y.
                })
                CreateByteField (CMA0, 0x02, IOL0)
                CreateByteField (CMA0, 0x03, IOH0)
                CreateByteField (CMA0, 0x04, IOL1)
                CreateByteField (CMA0, 0x05, IOH1)
                CreateWordField (CMA0, 0x09, IQR)
                Acquire (MTX, 0xFFFF)
                SIOD (0x04)
                CSIO (0x55)
                IOL0 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                IOL1 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                IOH0 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                IOH1 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                IQR = (One << INTR) /* \_SB_.PCI0.ISA_.INTR */
                CSIO (0xAA)
                Release (MTX)
                Return (CMA0) /* \_SB_.PCI0.ISA_.COMA._CRS.CMA0 */
            }

            Method (_PRS, 0, NotSerialized)  // _PRS: Possible Resource Settings
            {
                Name (CMA1, Buffer (0x33)
                {
                    /* 0000 */  0x30, 0x47, 0x01, 0xF8, 0x03, 0xF8, 0x03, 0x08,  // 0G......
                    /* 0008 */  0x08, 0x22, 0x10, 0x00, 0x30, 0x47, 0x01, 0xE8,  // ."..0G..
                    /* 0010 */  0x03, 0xE8, 0x03, 0x08, 0x08, 0x22, 0x10, 0x00,  // ....."..
                    /* 0018 */  0x30, 0x47, 0x01, 0xF8, 0x02, 0xF8, 0x02, 0x08,  // 0G......
                    /* 0020 */  0x08, 0x22, 0x08, 0x00, 0x30, 0x47, 0x01, 0xE8,  // ."..0G..
                    /* 0028 */  0x02, 0xE8, 0x02, 0x08, 0x08, 0x22, 0x08, 0x00,  // ....."..
                    /* 0030 */  0x38, 0x79, 0x00                                 // 8y.
                })
                Return (CMA1) /* \_SB_.PCI0.ISA_.COMA._PRS.CMA1 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateByteField (Arg0, 0x02, IOLO)
                CreateByteField (Arg0, 0x03, IOHI)
                CreateWordField (Arg0, 0x09, IQR)
                Acquire (MTX, 0xFFFF)
                SIOD (0x04)
                CSIO (0x55)
                IOAL = IOLO /* \_SB_.PCI0.ISA_.COMA._SRS.IOLO */
                IOAH = IOHI /* \_SB_.PCI0.ISA_.COMA._SRS.IOHI */
                FindSetRightBit (IQR, Local0)
                INTR = (Local0 - One)
                If ((IOHI == 0x03))
                {
                    If ((IOLO == 0xF8))
                    {
                        NSCA = Zero
                    }

                    If ((IOLO == 0xE8))
                    {
                        NSCA = 0x07
                    }
                }

                If ((IOHI == 0x02))
                {
                    If ((IOLO == 0xF8))
                    {
                        NSCA = One
                    }

                    If ((IOLO == 0xE8))
                    {
                        NSCA = 0x05
                    }
                }

                ACTR = One
                CSIO (0xAA)
                Release (MTX)
            }
        }

        Device (COMB)
        {
            Name (_HID, EisaId ("PNP0501") /* 16550A-compatible COM Serial Port */)  // _HID: Hardware ID
            Name (_UID, 0x02)  // _UID: Unique ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                Name (RET, Zero)
                Acquire (MTX, 0xFFFF)
                SIOD (0x05)
                If (GCS2 ())
                {
                    CSIO (0x55)
                    If (ACTR)
                    {
                        CSIO (0xAA)
                        RET = 0x0F
                    }
                    Else
                    {
                        CSIO (0xAA)
                        RET = 0x0D
                    }
                }
                Else
                {
                    CSIO (0xAA)
                    RET = Zero
                }

                Release (MTX)
                Return (RET) /* \_SB_.PCI0.ISA_.COMB._STA.RET_ */
            }

            Method (_DIS, 0, NotSerialized)  // _DIS: Disable Device
            {
                Acquire (MTX, 0xFFFF)
                SIOD (0x05)
                CSIO (0x55)
                INTR = Zero
                Local0 = OPT1 /* \_SB_.PCI0.ISA_.OPT1 */
                Local0 |= 0x20
                OPT1 = Local0
                ACTR = Zero
                CSIO (0xAA)
                Release (MTX)
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                Name (CMB0, Buffer (0x0D)
                {
                    /* 0000 */  0x47, 0x01, 0xF8, 0x03, 0xF8, 0x03, 0x08, 0x08,  // G.......
                    /* 0008 */  0x22, 0x10, 0x00, 0x79, 0x00                     // "..y.
                })
                CreateByteField (CMB0, 0x02, IOL0)
                CreateByteField (CMB0, 0x03, IOH0)
                CreateByteField (CMB0, 0x04, IOL1)
                CreateByteField (CMB0, 0x05, IOH1)
                CreateWordField (CMB0, 0x09, IQR)
                Acquire (MTX, 0xFFFF)
                SIOD (0x05)
                CSIO (0x55)
                IOL0 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                IOL1 = IOAL /* \_SB_.PCI0.ISA_.IOAL */
                IOH0 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                IOH1 = IOAH /* \_SB_.PCI0.ISA_.IOAH */
                IQR = (One << INTR) /* \_SB_.PCI0.ISA_.INTR */
                CSIO (0xAA)
                Release (MTX)
                Return (CMB0) /* \_SB_.PCI0.ISA_.COMB._CRS.CMB0 */
            }

            Method (_PRS, 0, NotSerialized)  // _PRS: Possible Resource Settings
            {
                Name (CMB1, Buffer (0x33)
                {
                    /* 0000 */  0x30, 0x47, 0x01, 0xF8, 0x02, 0xF8, 0x02, 0x08,  // 0G......
                    /* 0008 */  0x08, 0x22, 0x08, 0x00, 0x30, 0x47, 0x01, 0xE8,  // ."..0G..
                    /* 0010 */  0x02, 0xE8, 0x02, 0x08, 0x08, 0x22, 0x08, 0x00,  // ....."..
                    /* 0018 */  0x30, 0x47, 0x01, 0xF8, 0x03, 0xF8, 0x03, 0x08,  // 0G......
                    /* 0020 */  0x08, 0x22, 0x10, 0x00, 0x30, 0x47, 0x01, 0xE8,  // ."..0G..
                    /* 0028 */  0x03, 0xE8, 0x03, 0x08, 0x08, 0x22, 0x10, 0x00,  // ....."..
                    /* 0030 */  0x38, 0x79, 0x00                                 // 8y.
                })
                Return (CMB1) /* \_SB_.PCI0.ISA_.COMB._PRS.CMB1 */
            }

            Method (_SRS, 1, NotSerialized)  // _SRS: Set Resource Settings
            {
                CreateByteField (Arg0, 0x02, IOLO)
                CreateByteField (Arg0, 0x03, IOHI)
                CreateWordField (Arg0, 0x09, IQR)
                Acquire (MTX, 0xFFFF)
                SIOD (0x05)
                CSIO (0x55)
                IOAL = IOLO /* \_SB_.PCI0.ISA_.COMB._SRS.IOLO */
                IOAH = IOHI /* \_SB_.PCI0.ISA_.COMB._SRS.IOHI */
                FindSetRightBit (IQR, Local0)
                INTR = (Local0 - One)
                If ((IOHI == 0x03))
                {
                    If ((IOLO == 0xF8))
                    {
                        NSCB = Zero
                    }

                    If ((IOLO == 0xE8))
                    {
                        NSCB = 0x07
                    }
                }

                If ((IOHI == 0x02))
                {
                    If ((IOLO == 0xF8))
                    {
                        NSCB = One
                    }

                    If ((IOLO == 0xE8))
                    {
                        NSCB = 0x05
                    }
                }

                ACTR = One
                Local0 = OPT1 /* \_SB_.PCI0.ISA_.OPT1 */
                Local0 &= 0xDF
                OPT1 = Local0
                CSIO (0xAA)
                Release (MTX)
            }
        }
    }

    Scope (_SB.PCI0.ISA)
    {
        Device (TPM)
        {
            Name (_HID, EisaId ("PNP0C31"))  // _HID: Hardware ID
            Name (_CID, EisaId ("PNP0C31"))  // _CID: Compatible ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (GTPM ())
                {
                    Return (Zero)
                }

                If (GCTP ())
                {
                    Return (0x0F)
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                If (GTPM ())
                {
                    Return (Zero)
                }

                If (GCTP ())
                {
                    Return (Buffer (0x16)
                    {
                        /* 0000 */  0x86, 0x09, 0x00, 0x01, 0x00, 0x00, 0xD4, 0xFE,  // ........
                        /* 0008 */  0x00, 0x50, 0x00, 0x00, 0x47, 0x01, 0xB0, 0x0C,  // .P..G...
                        /* 0010 */  0xB0, 0x0C, 0x08, 0x10, 0x79, 0x00               // ....y.
                    })
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_DSM, 4, NotSerialized)  // _DSM: Device-Specific Method
            {
                If ((ToBuffer (Arg0) == ToUUID ("3dddfaa6-361b-4eb4-a424-8d10089d1653") /* Physical Presence Interface */))
                {
                    Name (_T_0, Zero)  // _T_x: Emitted by ASL Compiler, x=0-9, A-Z
                    _T_0 = ToInteger (Arg2)
                    If ((_T_0 == Zero))
                    {
                        Return (Buffer (One)
                        {
                             0x3F                                             // ?
                        })
                    }
                    ElseIf ((_T_0 == One))
                    {
                        Return ("1.0")
                    }
                    ElseIf ((_T_0 == 0x02))
                    {
                        Local0 = ToInteger (Arg3)
                        Local0 &= 0x0F
                        CMWR (0x7E, Local0)
                        Return (Zero)
                    }
                    ElseIf ((_T_0 == 0x03))
                    {
                        Local0 = CMRD (0x7E)
                        Local0 &= 0x0F
                        Return (PPR2 (Local0))
                    }
                    ElseIf ((_T_0 == 0x04))
                    {
                        Return (0x02)
                    }
                    ElseIf ((_T_0 == 0x05))
                    {
                        Local0 = CMRD (0x7E)
                        Local0 >>= 0x04
                        Local1 = CMRD (0x7F)
                        Local1 &= 0x7F
                        Return (PPR3 (Local0, Local1))
                    }
                    ElseIf ((_T_0 == 0x06))
                    {
                        Name (_T_1, "")  // _T_x: Emitted by ASL Compiler, x=0-9, A-Z
                        _T_1 = ToString (Arg3, Ones)
                        If ((_T_1 == "en"))
                        {
                            Return (Zero)
                        }
                        Else
                        {
                            Return (One)
                        }
                    }
                    Else
                    {
                        Return (Buffer (One)
                        {
                             0x00                                             // .
                        })
                    }
                }

                If ((ToBuffer (Arg0) == ToUUID ("376054ed-cc13-4675-901c-4756d7f2d45d") /* TPM Memory Clear */))
                {
                    Name (_T_2, Zero)  // _T_x: Emitted by ASL Compiler, x=0-9, A-Z
                    _T_2 = ToInteger (Arg2)
                    If ((_T_2 == Zero))
                    {
                        Return (Buffer (One)
                        {
                             0x01                                             // .
                        })
                    }
                    ElseIf ((_T_2 == One))
                    {
                        Local1 = SMI (0xBC, (ToInteger (Arg3) & One))
                        Return (ToInteger (Local1))
                    }
                }

                Return (Buffer (One)
                {
                     0x00                                             // .
                })
            }

            Method (PPR2, 1, NotSerialized)
            {
                Name (_T_0, Zero)  // _T_x: Emitted by ASL Compiler, x=0-9, A-Z
                _T_0 = ToInteger (Arg0)
                If ((_T_0 == Zero))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        Zero
                    })
                }
                ElseIf ((_T_0 == One))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        One
                    })
                }
                ElseIf ((_T_0 == 0x02))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x02
                    })
                }
                ElseIf ((_T_0 == 0x03))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x03
                    })
                }
                ElseIf ((_T_0 == 0x04))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x04
                    })
                }
                ElseIf ((_T_0 == 0x05))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x05
                    })
                }
                ElseIf ((_T_0 == 0x06))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x06
                    })
                }
                ElseIf ((_T_0 == 0x07))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x07
                    })
                }
                ElseIf ((_T_0 == 0x08))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x08
                    })
                }
                ElseIf ((_T_0 == 0x09))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x09
                    })
                }
                ElseIf ((_T_0 == 0x0A))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x0A
                    })
                }
                ElseIf ((_T_0 == 0x0B))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x0B
                    })
                }
                ElseIf ((_T_0 == 0x0C))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x0C
                    })
                }
                ElseIf ((_T_0 == 0x0D))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x0D
                    })
                }
                ElseIf ((_T_0 == 0x0E))
                {
                    Return (Package (0x02)
                    {
                        Zero, 
                        0x0E
                    })
                }

                Return (Package (0x02)
                {
                    One, 
                    Zero
                })
            }

            Method (PPR3, 2, NotSerialized)
            {
                If ((Arg1 == Zero))
                {
                    Name (_T_0, Zero)  // _T_x: Emitted by ASL Compiler, x=0-9, A-Z
                    _T_0 = ToInteger (Arg0)
                    If ((_T_0 == Zero))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            Zero, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == One))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            One, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x02))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x02, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x03))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x03, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x04))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x04, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x05))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x05, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x06))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x06, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x07))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x07, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x08))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x08, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x09))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x09, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x0A))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0A, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x0B))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0B, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x0C))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0C, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x0D))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0D, 
                            Zero
                        })
                    }
                    ElseIf ((_T_0 == 0x0E))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0E, 
                            Zero
                        })
                    }

                    Return (Package (0x03)
                    {
                        One, 
                        Zero, 
                        Zero
                    })
                }
                Else
                {
                    Name (_T_1, Zero)  // _T_x: Emitted by ASL Compiler, x=0-9, A-Z
                    _T_1 = ToInteger (Arg0)
                    If ((_T_1 == Zero))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            Zero, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == One))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            One, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x02))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x02, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x03))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x03, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x04))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x04, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x05))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x05, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x06))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x06, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x07))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x07, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x08))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x08, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x09))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x09, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x0A))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0A, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x0B))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0B, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x0C))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0C, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x0D))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0D, 
                            0xFFFFFFF0
                        })
                    }
                    ElseIf ((_T_1 == 0x0E))
                    {
                        Return (Package (0x03)
                        {
                            Zero, 
                            0x0E, 
                            0xFFFFFFF0
                        })
                    }

                    Return (Package (0x03)
                    {
                        One, 
                        Zero, 
                        Zero
                    })
                }
            }
        }

        Device (TCM)
        {
            Name (_HID, EisaId ("ZIC0101"))  // _HID: Hardware ID
            Method (_STA, 0, NotSerialized)  // _STA: Status
            {
                If (!GTPM ())
                {
                    Return (Zero)
                }

                If (GCTP ())
                {
                    Return (0x0F)
                }
                Else
                {
                    Return (Zero)
                }
            }

            Method (_CRS, 0, NotSerialized)  // _CRS: Current Resource Settings
            {
                If ((GTPM () && GCTP ()))
                {
                    Return (Buffer (0x0E)
                    {
                        /* 0000 */  0x86, 0x09, 0x00, 0x01, 0x00, 0x00, 0xD4, 0xFE,  // ........
                        /* 0008 */  0x00, 0x50, 0x00, 0x00, 0x79, 0x00               // .P..y.
                    })
                }
                Else
                {
                    Return (Zero)
                }
            }
        }
    }
}

