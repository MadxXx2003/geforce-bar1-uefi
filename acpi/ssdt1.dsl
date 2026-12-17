/*
 * Intel ACPI Component Architecture
 * AML/ASL+ Disassembler version 20260408 (32-bit version)
 * Copyright (c) 2000 - 2026 Intel Corporation
 * 
 * Disassembling to symbolic ASL+ operators
 *
 * Disassembly of I:/ACPI/ssdt1.dat
 *
 * Original Table Header:
 *     Signature        "SSDT"
 *     Length           0x00002454 (9300)
 *     Revision         0x01
 *     Checksum         0x8A
 *     OEM ID           "INTEL"
 *     OEM Table ID     "PPM RCM "
 *     OEM Revision     0x80000001 (2147483649)
 *     Compiler ID      "INTL"
 *     Compiler Version 0x20061109 (537268489)
 */
DefinitionBlock ("", "SSDT", 1, "INTEL", "PPM RCM ", 0x80000001)
{
    External (_PR_.CPU1, DeviceObj)
    External (_PR_.CPU2, DeviceObj)
    External (_PR_.CPU3, DeviceObj)
    External (_PR_.CPU4, DeviceObj)
    External (_PR_.CPU5, DeviceObj)
    External (_PR_.CPU6, DeviceObj)
    External (_PR_.CPU7, DeviceObj)
    External (_PR_.CPU8, DeviceObj)

    Scope (\_PR.CPU1)
    {
        Name (TYPE, 0x00000000)
        Name (PSEN, 0x00000001)
        Name (CSEN, 0x00000001)
        Name (MWOS, 0x00000001)
        Name (TSEN, 0x00000000)
        Method (_PDC, 1, NotSerialized)  // _PDC: Processor Driver Capabilities
        {
            CreateDWordField (Arg0, 0x08, CAPA)
            TYPE = CAPA /* \_PR_.CPU1._PDC.CAPA */
            CreateDWordField (Arg0, 0x00, REVS)
            CreateDWordField (Arg0, 0x04, SIZE)
            Local0 = SizeOf (Arg0)
            Local1 = (Local0 - 0x08)
            CreateField (Arg0, 0x40, (Local1 * 0x08), TEMP)
            Name (STS0, Buffer (0x04)
            {
                 0x00, 0x00, 0x00, 0x00                           // ....
            })
            Concatenate (STS0, TEMP, Local2)
            _OSC (ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */, REVS, SIZE, Local2)
        }

        Method (_OSC, 4, NotSerialized)  // _OSC: Operating System Capabilities
        {
            CreateDWordField (Arg3, 0x04, CAPA)
            TYPE = CAPA /* \_PR_.CPU1._OSC.CAPA */
            CreateDWordField (Arg3, 0x00, STS0)
            CreateDWordField (Arg3, 0x04, CAP0)
            CreateDWordField (Arg0, 0x00, IID0)
            CreateDWordField (Arg0, 0x04, IID1)
            CreateDWordField (Arg0, 0x08, IID2)
            CreateDWordField (Arg0, 0x0C, IID3)
            Name (UID0, ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */)
            CreateDWordField (Arg0, 0x00, EID0)
            CreateDWordField (Arg0, 0x04, EID1)
            CreateDWordField (Arg0, 0x08, EID2)
            CreateDWordField (Arg0, 0x0C, EID3)
            If (!(((IID0 == EID0) && (IID1 == EID1)) && ((
                IID2 == EID2) && (IID3 == EID3))))
            {
                STS0 [0x00] = 0x06
                Return (Arg3)
            }

            If ((Arg1 != 0x01))
            {
                STS0 [0x00] = 0x0A
                Return (Arg3)
            }

            If ((STS0 & 0x01))
            {
                CAP0 &= 0x0BFF
                Return (Arg3)
            }

            CAP0 &= 0x0BFF
            TYPE = CAP0 /* \_PR_.CPU1._OSC.CAP0 */
            Return (Arg3)
        }

        Method (_PSS, 0, NotSerialized)  // _PSS: Performance Supported States
        {
            If (PSEN)
            {
                Return (Package (0x0A)
                {
                    Package (0x06)
                    {
                        0x00000A65, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000015, 
                        0x00000015
                    }, 

                    Package (0x06)
                    {
                        0x00000A64, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000014, 
                        0x00000014
                    }, 

                    Package (0x06)
                    {
                        0x000009DF, 
                        0x000101D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000013, 
                        0x00000013
                    }, 

                    Package (0x06)
                    {
                        0x0000095A, 
                        0x0000EE48, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000012, 
                        0x00000012
                    }, 

                    Package (0x06)
                    {
                        0x000008D5, 
                        0x0000C350, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000011, 
                        0x00000011
                    }, 

                    Package (0x06)
                    {
                        0x00000850, 
                        0x0000AFC8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000010, 
                        0x00000010
                    }, 

                    Package (0x06)
                    {
                        0x000007CB, 
                        0x00009088, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000F, 
                        0x0000000F
                    }, 

                    Package (0x06)
                    {
                        0x00000746, 
                        0x000084D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000E, 
                        0x0000000E
                    }, 

                    Package (0x06)
                    {
                        0x000006C1, 
                        0x00006978, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000D, 
                        0x0000000D
                    }, 

                    Package (0x06)
                    {
                        0x0000063C, 
                        0x000061A8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000C, 
                        0x0000000C
                    }
                })
            }

            Return (Zero)
        }

        Method (_PCT, 0, NotSerialized)  // _PCT: Performance Control
        {
            Return (Package (0x02)
            {
                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x99,  // ....@...
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }, 

                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x10, 0x00, 0x00, 0x98,  // ........
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }
            })
        }

        Method (_PPC, 0, NotSerialized)  // _PPC: Performance Present Capabilities
        {
            Return (Zero)
        }

        Method (_PSD, 0, NotSerialized)  // _PSD: Power State Dependencies
        {
            If ((TYPE & 0x00000820))
            {
                Return (Package (0x01)
                {
                    Package (0x05)
                    {
                        0x05, 
                        0x00, 
                        0x00000000, 
                        0x000000FE, 
                        0x00000008
                    }
                })
            }

            Return (Zero)
        }

        Method (_CST, 0, NotSerialized)  // _CST: C-States
        {
            If (CSEN)
            {
                If ((MWOS && (TYPE & 0x0200)))
                {
                    Return (Package (0x04)
                    {
                        0x03, 
                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x00,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x01, 
                            0x0001, 
                            0x000003E8
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x10,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x02, 
                            0x0040, 
                            0x000001F4
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x20,  // ....... 
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x03, 
                            0x0060, 
                            0x0000015E
                        }
                    })
                }

                Return (Package (0x04)
                {
                    0x03, 
                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00,  // ........
                            /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x01, 
                        0x0001, 
                        0x000003E8
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x14,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x02, 
                        0x0040, 
                        0x000001F4
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x15,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x03, 
                        0x0060, 
                        0x0000015E
                    }
                })
            }

            Return (Zero)
        }
    }

    Scope (\_PR.CPU2)
    {
        Name (TYPE, 0x00000000)
        Name (PSEN, 0x00000001)
        Name (CSEN, 0x00000001)
        Name (MWOS, 0x00000001)
        Name (TSEN, 0x00000000)
        Method (_PDC, 1, NotSerialized)  // _PDC: Processor Driver Capabilities
        {
            CreateDWordField (Arg0, 0x08, CAPA)
            TYPE = CAPA /* \_PR_.CPU2._PDC.CAPA */
            CreateDWordField (Arg0, 0x00, REVS)
            CreateDWordField (Arg0, 0x04, SIZE)
            Local0 = SizeOf (Arg0)
            Local1 = (Local0 - 0x08)
            CreateField (Arg0, 0x40, (Local1 * 0x08), TEMP)
            Name (STS0, Buffer (0x04)
            {
                 0x00, 0x00, 0x00, 0x00                           // ....
            })
            Concatenate (STS0, TEMP, Local2)
            _OSC (ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */, REVS, SIZE, Local2)
        }

        Method (_OSC, 4, NotSerialized)  // _OSC: Operating System Capabilities
        {
            CreateDWordField (Arg3, 0x04, CAPA)
            TYPE = CAPA /* \_PR_.CPU2._OSC.CAPA */
            CreateDWordField (Arg3, 0x00, STS0)
            CreateDWordField (Arg3, 0x04, CAP0)
            CreateDWordField (Arg0, 0x00, IID0)
            CreateDWordField (Arg0, 0x04, IID1)
            CreateDWordField (Arg0, 0x08, IID2)
            CreateDWordField (Arg0, 0x0C, IID3)
            Name (UID0, ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */)
            CreateDWordField (Arg0, 0x00, EID0)
            CreateDWordField (Arg0, 0x04, EID1)
            CreateDWordField (Arg0, 0x08, EID2)
            CreateDWordField (Arg0, 0x0C, EID3)
            If (!(((IID0 == EID0) && (IID1 == EID1)) && ((
                IID2 == EID2) && (IID3 == EID3))))
            {
                STS0 [0x00] = 0x06
                Return (Arg3)
            }

            If ((Arg1 != 0x01))
            {
                STS0 [0x00] = 0x0A
                Return (Arg3)
            }

            If ((STS0 & 0x01))
            {
                CAP0 &= 0x0BFF
                Return (Arg3)
            }

            CAP0 &= 0x0BFF
            TYPE = CAP0 /* \_PR_.CPU2._OSC.CAP0 */
            Return (Arg3)
        }

        Method (_PSS, 0, NotSerialized)  // _PSS: Performance Supported States
        {
            If (PSEN)
            {
                Return (Package (0x0A)
                {
                    Package (0x06)
                    {
                        0x00000A65, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000015, 
                        0x00000015
                    }, 

                    Package (0x06)
                    {
                        0x00000A64, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000014, 
                        0x00000014
                    }, 

                    Package (0x06)
                    {
                        0x000009DF, 
                        0x000101D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000013, 
                        0x00000013
                    }, 

                    Package (0x06)
                    {
                        0x0000095A, 
                        0x0000EE48, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000012, 
                        0x00000012
                    }, 

                    Package (0x06)
                    {
                        0x000008D5, 
                        0x0000C350, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000011, 
                        0x00000011
                    }, 

                    Package (0x06)
                    {
                        0x00000850, 
                        0x0000AFC8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000010, 
                        0x00000010
                    }, 

                    Package (0x06)
                    {
                        0x000007CB, 
                        0x00009088, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000F, 
                        0x0000000F
                    }, 

                    Package (0x06)
                    {
                        0x00000746, 
                        0x000084D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000E, 
                        0x0000000E
                    }, 

                    Package (0x06)
                    {
                        0x000006C1, 
                        0x00006978, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000D, 
                        0x0000000D
                    }, 

                    Package (0x06)
                    {
                        0x0000063C, 
                        0x000061A8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000C, 
                        0x0000000C
                    }
                })
            }

            Return (Zero)
        }

        Method (_PCT, 0, NotSerialized)  // _PCT: Performance Control
        {
            Return (Package (0x02)
            {
                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x99,  // ....@...
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }, 

                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x10, 0x00, 0x00, 0x98,  // ........
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }
            })
        }

        Method (_PPC, 0, NotSerialized)  // _PPC: Performance Present Capabilities
        {
            Return (Zero)
        }

        Method (_PSD, 0, NotSerialized)  // _PSD: Power State Dependencies
        {
            If ((TYPE & 0x00000820))
            {
                Return (Package (0x01)
                {
                    Package (0x05)
                    {
                        0x05, 
                        0x00, 
                        0x00000000, 
                        0x000000FE, 
                        0x00000008
                    }
                })
            }

            Return (Zero)
        }

        Method (_CST, 0, NotSerialized)  // _CST: C-States
        {
            If (CSEN)
            {
                If ((MWOS && (TYPE & 0x0200)))
                {
                    Return (Package (0x04)
                    {
                        0x03, 
                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x00,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x01, 
                            0x0001, 
                            0x000003E8
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x10,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x02, 
                            0x0040, 
                            0x000001F4
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x20,  // ....... 
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x03, 
                            0x0060, 
                            0x0000015E
                        }
                    })
                }

                Return (Package (0x04)
                {
                    0x03, 
                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00,  // ........
                            /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x01, 
                        0x0001, 
                        0x000003E8
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x14,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x02, 
                        0x0040, 
                        0x000001F4
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x15,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x03, 
                        0x0060, 
                        0x0000015E
                    }
                })
            }

            Return (Zero)
        }
    }

    Scope (\_PR.CPU3)
    {
        Name (TYPE, 0x00000000)
        Name (PSEN, 0x00000001)
        Name (CSEN, 0x00000001)
        Name (MWOS, 0x00000001)
        Name (TSEN, 0x00000000)
        Method (_PDC, 1, NotSerialized)  // _PDC: Processor Driver Capabilities
        {
            CreateDWordField (Arg0, 0x08, CAPA)
            TYPE = CAPA /* \_PR_.CPU3._PDC.CAPA */
            CreateDWordField (Arg0, 0x00, REVS)
            CreateDWordField (Arg0, 0x04, SIZE)
            Local0 = SizeOf (Arg0)
            Local1 = (Local0 - 0x08)
            CreateField (Arg0, 0x40, (Local1 * 0x08), TEMP)
            Name (STS0, Buffer (0x04)
            {
                 0x00, 0x00, 0x00, 0x00                           // ....
            })
            Concatenate (STS0, TEMP, Local2)
            _OSC (ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */, REVS, SIZE, Local2)
        }

        Method (_OSC, 4, NotSerialized)  // _OSC: Operating System Capabilities
        {
            CreateDWordField (Arg3, 0x04, CAPA)
            TYPE = CAPA /* \_PR_.CPU3._OSC.CAPA */
            CreateDWordField (Arg3, 0x00, STS0)
            CreateDWordField (Arg3, 0x04, CAP0)
            CreateDWordField (Arg0, 0x00, IID0)
            CreateDWordField (Arg0, 0x04, IID1)
            CreateDWordField (Arg0, 0x08, IID2)
            CreateDWordField (Arg0, 0x0C, IID3)
            Name (UID0, ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */)
            CreateDWordField (Arg0, 0x00, EID0)
            CreateDWordField (Arg0, 0x04, EID1)
            CreateDWordField (Arg0, 0x08, EID2)
            CreateDWordField (Arg0, 0x0C, EID3)
            If (!(((IID0 == EID0) && (IID1 == EID1)) && ((
                IID2 == EID2) && (IID3 == EID3))))
            {
                STS0 [0x00] = 0x06
                Return (Arg3)
            }

            If ((Arg1 != 0x01))
            {
                STS0 [0x00] = 0x0A
                Return (Arg3)
            }

            If ((STS0 & 0x01))
            {
                CAP0 &= 0x0BFF
                Return (Arg3)
            }

            CAP0 &= 0x0BFF
            TYPE = CAP0 /* \_PR_.CPU3._OSC.CAP0 */
            Return (Arg3)
        }

        Method (_PSS, 0, NotSerialized)  // _PSS: Performance Supported States
        {
            If (PSEN)
            {
                Return (Package (0x0A)
                {
                    Package (0x06)
                    {
                        0x00000A65, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000015, 
                        0x00000015
                    }, 

                    Package (0x06)
                    {
                        0x00000A64, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000014, 
                        0x00000014
                    }, 

                    Package (0x06)
                    {
                        0x000009DF, 
                        0x000101D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000013, 
                        0x00000013
                    }, 

                    Package (0x06)
                    {
                        0x0000095A, 
                        0x0000EE48, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000012, 
                        0x00000012
                    }, 

                    Package (0x06)
                    {
                        0x000008D5, 
                        0x0000C350, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000011, 
                        0x00000011
                    }, 

                    Package (0x06)
                    {
                        0x00000850, 
                        0x0000AFC8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000010, 
                        0x00000010
                    }, 

                    Package (0x06)
                    {
                        0x000007CB, 
                        0x00009088, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000F, 
                        0x0000000F
                    }, 

                    Package (0x06)
                    {
                        0x00000746, 
                        0x000084D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000E, 
                        0x0000000E
                    }, 

                    Package (0x06)
                    {
                        0x000006C1, 
                        0x00006978, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000D, 
                        0x0000000D
                    }, 

                    Package (0x06)
                    {
                        0x0000063C, 
                        0x000061A8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000C, 
                        0x0000000C
                    }
                })
            }

            Return (Zero)
        }

        Method (_PCT, 0, NotSerialized)  // _PCT: Performance Control
        {
            Return (Package (0x02)
            {
                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x99,  // ....@...
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }, 

                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x10, 0x00, 0x00, 0x98,  // ........
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }
            })
        }

        Method (_PPC, 0, NotSerialized)  // _PPC: Performance Present Capabilities
        {
            Return (Zero)
        }

        Method (_PSD, 0, NotSerialized)  // _PSD: Power State Dependencies
        {
            If ((TYPE & 0x00000820))
            {
                Return (Package (0x01)
                {
                    Package (0x05)
                    {
                        0x05, 
                        0x00, 
                        0x00000000, 
                        0x000000FE, 
                        0x00000008
                    }
                })
            }

            Return (Zero)
        }

        Method (_CST, 0, NotSerialized)  // _CST: C-States
        {
            If (CSEN)
            {
                If ((MWOS && (TYPE & 0x0200)))
                {
                    Return (Package (0x04)
                    {
                        0x03, 
                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x00,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x01, 
                            0x0001, 
                            0x000003E8
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x10,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x02, 
                            0x0040, 
                            0x000001F4
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x20,  // ....... 
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x03, 
                            0x0060, 
                            0x0000015E
                        }
                    })
                }

                Return (Package (0x04)
                {
                    0x03, 
                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00,  // ........
                            /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x01, 
                        0x0001, 
                        0x000003E8
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x14,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x02, 
                        0x0040, 
                        0x000001F4
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x15,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x03, 
                        0x0060, 
                        0x0000015E
                    }
                })
            }

            Return (Zero)
        }
    }

    Scope (\_PR.CPU4)
    {
        Name (TYPE, 0x00000000)
        Name (PSEN, 0x00000001)
        Name (CSEN, 0x00000001)
        Name (MWOS, 0x00000001)
        Name (TSEN, 0x00000000)
        Method (_PDC, 1, NotSerialized)  // _PDC: Processor Driver Capabilities
        {
            CreateDWordField (Arg0, 0x08, CAPA)
            TYPE = CAPA /* \_PR_.CPU4._PDC.CAPA */
            CreateDWordField (Arg0, 0x00, REVS)
            CreateDWordField (Arg0, 0x04, SIZE)
            Local0 = SizeOf (Arg0)
            Local1 = (Local0 - 0x08)
            CreateField (Arg0, 0x40, (Local1 * 0x08), TEMP)
            Name (STS0, Buffer (0x04)
            {
                 0x00, 0x00, 0x00, 0x00                           // ....
            })
            Concatenate (STS0, TEMP, Local2)
            _OSC (ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */, REVS, SIZE, Local2)
        }

        Method (_OSC, 4, NotSerialized)  // _OSC: Operating System Capabilities
        {
            CreateDWordField (Arg3, 0x04, CAPA)
            TYPE = CAPA /* \_PR_.CPU4._OSC.CAPA */
            CreateDWordField (Arg3, 0x00, STS0)
            CreateDWordField (Arg3, 0x04, CAP0)
            CreateDWordField (Arg0, 0x00, IID0)
            CreateDWordField (Arg0, 0x04, IID1)
            CreateDWordField (Arg0, 0x08, IID2)
            CreateDWordField (Arg0, 0x0C, IID3)
            Name (UID0, ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */)
            CreateDWordField (Arg0, 0x00, EID0)
            CreateDWordField (Arg0, 0x04, EID1)
            CreateDWordField (Arg0, 0x08, EID2)
            CreateDWordField (Arg0, 0x0C, EID3)
            If (!(((IID0 == EID0) && (IID1 == EID1)) && ((
                IID2 == EID2) && (IID3 == EID3))))
            {
                STS0 [0x00] = 0x06
                Return (Arg3)
            }

            If ((Arg1 != 0x01))
            {
                STS0 [0x00] = 0x0A
                Return (Arg3)
            }

            If ((STS0 & 0x01))
            {
                CAP0 &= 0x0BFF
                Return (Arg3)
            }

            CAP0 &= 0x0BFF
            TYPE = CAP0 /* \_PR_.CPU4._OSC.CAP0 */
            Return (Arg3)
        }

        Method (_PSS, 0, NotSerialized)  // _PSS: Performance Supported States
        {
            If (PSEN)
            {
                Return (Package (0x0A)
                {
                    Package (0x06)
                    {
                        0x00000A65, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000015, 
                        0x00000015
                    }, 

                    Package (0x06)
                    {
                        0x00000A64, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000014, 
                        0x00000014
                    }, 

                    Package (0x06)
                    {
                        0x000009DF, 
                        0x000101D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000013, 
                        0x00000013
                    }, 

                    Package (0x06)
                    {
                        0x0000095A, 
                        0x0000EE48, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000012, 
                        0x00000012
                    }, 

                    Package (0x06)
                    {
                        0x000008D5, 
                        0x0000C350, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000011, 
                        0x00000011
                    }, 

                    Package (0x06)
                    {
                        0x00000850, 
                        0x0000AFC8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000010, 
                        0x00000010
                    }, 

                    Package (0x06)
                    {
                        0x000007CB, 
                        0x00009088, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000F, 
                        0x0000000F
                    }, 

                    Package (0x06)
                    {
                        0x00000746, 
                        0x000084D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000E, 
                        0x0000000E
                    }, 

                    Package (0x06)
                    {
                        0x000006C1, 
                        0x00006978, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000D, 
                        0x0000000D
                    }, 

                    Package (0x06)
                    {
                        0x0000063C, 
                        0x000061A8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000C, 
                        0x0000000C
                    }
                })
            }

            Return (Zero)
        }

        Method (_PCT, 0, NotSerialized)  // _PCT: Performance Control
        {
            Return (Package (0x02)
            {
                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x99,  // ....@...
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }, 

                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x10, 0x00, 0x00, 0x98,  // ........
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }
            })
        }

        Method (_PPC, 0, NotSerialized)  // _PPC: Performance Present Capabilities
        {
            Return (Zero)
        }

        Method (_PSD, 0, NotSerialized)  // _PSD: Power State Dependencies
        {
            If ((TYPE & 0x00000820))
            {
                Return (Package (0x01)
                {
                    Package (0x05)
                    {
                        0x05, 
                        0x00, 
                        0x00000000, 
                        0x000000FE, 
                        0x00000008
                    }
                })
            }

            Return (Zero)
        }

        Method (_CST, 0, NotSerialized)  // _CST: C-States
        {
            If (CSEN)
            {
                If ((MWOS && (TYPE & 0x0200)))
                {
                    Return (Package (0x04)
                    {
                        0x03, 
                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x00,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x01, 
                            0x0001, 
                            0x000003E8
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x10,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x02, 
                            0x0040, 
                            0x000001F4
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x20,  // ....... 
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x03, 
                            0x0060, 
                            0x0000015E
                        }
                    })
                }

                Return (Package (0x04)
                {
                    0x03, 
                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00,  // ........
                            /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x01, 
                        0x0001, 
                        0x000003E8
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x14,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x02, 
                        0x0040, 
                        0x000001F4
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x15,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x03, 
                        0x0060, 
                        0x0000015E
                    }
                })
            }

            Return (Zero)
        }
    }

    Scope (\_PR.CPU5)
    {
        Name (TYPE, 0x00000000)
        Name (PSEN, 0x00000001)
        Name (CSEN, 0x00000001)
        Name (MWOS, 0x00000001)
        Name (TSEN, 0x00000000)
        Method (_PDC, 1, NotSerialized)  // _PDC: Processor Driver Capabilities
        {
            CreateDWordField (Arg0, 0x08, CAPA)
            TYPE = CAPA /* \_PR_.CPU5._PDC.CAPA */
            CreateDWordField (Arg0, 0x00, REVS)
            CreateDWordField (Arg0, 0x04, SIZE)
            Local0 = SizeOf (Arg0)
            Local1 = (Local0 - 0x08)
            CreateField (Arg0, 0x40, (Local1 * 0x08), TEMP)
            Name (STS0, Buffer (0x04)
            {
                 0x00, 0x00, 0x00, 0x00                           // ....
            })
            Concatenate (STS0, TEMP, Local2)
            _OSC (ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */, REVS, SIZE, Local2)
        }

        Method (_OSC, 4, NotSerialized)  // _OSC: Operating System Capabilities
        {
            CreateDWordField (Arg3, 0x04, CAPA)
            TYPE = CAPA /* \_PR_.CPU5._OSC.CAPA */
            CreateDWordField (Arg3, 0x00, STS0)
            CreateDWordField (Arg3, 0x04, CAP0)
            CreateDWordField (Arg0, 0x00, IID0)
            CreateDWordField (Arg0, 0x04, IID1)
            CreateDWordField (Arg0, 0x08, IID2)
            CreateDWordField (Arg0, 0x0C, IID3)
            Name (UID0, ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */)
            CreateDWordField (Arg0, 0x00, EID0)
            CreateDWordField (Arg0, 0x04, EID1)
            CreateDWordField (Arg0, 0x08, EID2)
            CreateDWordField (Arg0, 0x0C, EID3)
            If (!(((IID0 == EID0) && (IID1 == EID1)) && ((
                IID2 == EID2) && (IID3 == EID3))))
            {
                STS0 [0x00] = 0x06
                Return (Arg3)
            }

            If ((Arg1 != 0x01))
            {
                STS0 [0x00] = 0x0A
                Return (Arg3)
            }

            If ((STS0 & 0x01))
            {
                CAP0 &= 0x0BFF
                Return (Arg3)
            }

            CAP0 &= 0x0BFF
            TYPE = CAP0 /* \_PR_.CPU5._OSC.CAP0 */
            Return (Arg3)
        }

        Method (_PSS, 0, NotSerialized)  // _PSS: Performance Supported States
        {
            If (PSEN)
            {
                Return (Package (0x0A)
                {
                    Package (0x06)
                    {
                        0x00000A65, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000015, 
                        0x00000015
                    }, 

                    Package (0x06)
                    {
                        0x00000A64, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000014, 
                        0x00000014
                    }, 

                    Package (0x06)
                    {
                        0x000009DF, 
                        0x000101D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000013, 
                        0x00000013
                    }, 

                    Package (0x06)
                    {
                        0x0000095A, 
                        0x0000EE48, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000012, 
                        0x00000012
                    }, 

                    Package (0x06)
                    {
                        0x000008D5, 
                        0x0000C350, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000011, 
                        0x00000011
                    }, 

                    Package (0x06)
                    {
                        0x00000850, 
                        0x0000AFC8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000010, 
                        0x00000010
                    }, 

                    Package (0x06)
                    {
                        0x000007CB, 
                        0x00009088, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000F, 
                        0x0000000F
                    }, 

                    Package (0x06)
                    {
                        0x00000746, 
                        0x000084D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000E, 
                        0x0000000E
                    }, 

                    Package (0x06)
                    {
                        0x000006C1, 
                        0x00006978, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000D, 
                        0x0000000D
                    }, 

                    Package (0x06)
                    {
                        0x0000063C, 
                        0x000061A8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000C, 
                        0x0000000C
                    }
                })
            }

            Return (Zero)
        }

        Method (_PCT, 0, NotSerialized)  // _PCT: Performance Control
        {
            Return (Package (0x02)
            {
                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x99,  // ....@...
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }, 

                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x10, 0x00, 0x00, 0x98,  // ........
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }
            })
        }

        Method (_PPC, 0, NotSerialized)  // _PPC: Performance Present Capabilities
        {
            Return (Zero)
        }

        Method (_PSD, 0, NotSerialized)  // _PSD: Power State Dependencies
        {
            If ((TYPE & 0x00000820))
            {
                Return (Package (0x01)
                {
                    Package (0x05)
                    {
                        0x05, 
                        0x00, 
                        0x00000000, 
                        0x000000FE, 
                        0x00000008
                    }
                })
            }

            Return (Zero)
        }

        Method (_CST, 0, NotSerialized)  // _CST: C-States
        {
            If (CSEN)
            {
                If ((MWOS && (TYPE & 0x0200)))
                {
                    Return (Package (0x04)
                    {
                        0x03, 
                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x00,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x01, 
                            0x0001, 
                            0x000003E8
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x10,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x02, 
                            0x0040, 
                            0x000001F4
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x20,  // ....... 
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x03, 
                            0x0060, 
                            0x0000015E
                        }
                    })
                }

                Return (Package (0x04)
                {
                    0x03, 
                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00,  // ........
                            /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x01, 
                        0x0001, 
                        0x000003E8
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x14,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x02, 
                        0x0040, 
                        0x000001F4
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x15,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x03, 
                        0x0060, 
                        0x0000015E
                    }
                })
            }

            Return (Zero)
        }
    }

    Scope (\_PR.CPU6)
    {
        Name (TYPE, 0x00000000)
        Name (PSEN, 0x00000001)
        Name (CSEN, 0x00000001)
        Name (MWOS, 0x00000001)
        Name (TSEN, 0x00000000)
        Method (_PDC, 1, NotSerialized)  // _PDC: Processor Driver Capabilities
        {
            CreateDWordField (Arg0, 0x08, CAPA)
            TYPE = CAPA /* \_PR_.CPU6._PDC.CAPA */
            CreateDWordField (Arg0, 0x00, REVS)
            CreateDWordField (Arg0, 0x04, SIZE)
            Local0 = SizeOf (Arg0)
            Local1 = (Local0 - 0x08)
            CreateField (Arg0, 0x40, (Local1 * 0x08), TEMP)
            Name (STS0, Buffer (0x04)
            {
                 0x00, 0x00, 0x00, 0x00                           // ....
            })
            Concatenate (STS0, TEMP, Local2)
            _OSC (ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */, REVS, SIZE, Local2)
        }

        Method (_OSC, 4, NotSerialized)  // _OSC: Operating System Capabilities
        {
            CreateDWordField (Arg3, 0x04, CAPA)
            TYPE = CAPA /* \_PR_.CPU6._OSC.CAPA */
            CreateDWordField (Arg3, 0x00, STS0)
            CreateDWordField (Arg3, 0x04, CAP0)
            CreateDWordField (Arg0, 0x00, IID0)
            CreateDWordField (Arg0, 0x04, IID1)
            CreateDWordField (Arg0, 0x08, IID2)
            CreateDWordField (Arg0, 0x0C, IID3)
            Name (UID0, ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */)
            CreateDWordField (Arg0, 0x00, EID0)
            CreateDWordField (Arg0, 0x04, EID1)
            CreateDWordField (Arg0, 0x08, EID2)
            CreateDWordField (Arg0, 0x0C, EID3)
            If (!(((IID0 == EID0) && (IID1 == EID1)) && ((
                IID2 == EID2) && (IID3 == EID3))))
            {
                STS0 [0x00] = 0x06
                Return (Arg3)
            }

            If ((Arg1 != 0x01))
            {
                STS0 [0x00] = 0x0A
                Return (Arg3)
            }

            If ((STS0 & 0x01))
            {
                CAP0 &= 0x0BFF
                Return (Arg3)
            }

            CAP0 &= 0x0BFF
            TYPE = CAP0 /* \_PR_.CPU6._OSC.CAP0 */
            Return (Arg3)
        }

        Method (_PSS, 0, NotSerialized)  // _PSS: Performance Supported States
        {
            If (PSEN)
            {
                Return (Package (0x0A)
                {
                    Package (0x06)
                    {
                        0x00000A65, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000015, 
                        0x00000015
                    }, 

                    Package (0x06)
                    {
                        0x00000A64, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000014, 
                        0x00000014
                    }, 

                    Package (0x06)
                    {
                        0x000009DF, 
                        0x000101D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000013, 
                        0x00000013
                    }, 

                    Package (0x06)
                    {
                        0x0000095A, 
                        0x0000EE48, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000012, 
                        0x00000012
                    }, 

                    Package (0x06)
                    {
                        0x000008D5, 
                        0x0000C350, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000011, 
                        0x00000011
                    }, 

                    Package (0x06)
                    {
                        0x00000850, 
                        0x0000AFC8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000010, 
                        0x00000010
                    }, 

                    Package (0x06)
                    {
                        0x000007CB, 
                        0x00009088, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000F, 
                        0x0000000F
                    }, 

                    Package (0x06)
                    {
                        0x00000746, 
                        0x000084D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000E, 
                        0x0000000E
                    }, 

                    Package (0x06)
                    {
                        0x000006C1, 
                        0x00006978, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000D, 
                        0x0000000D
                    }, 

                    Package (0x06)
                    {
                        0x0000063C, 
                        0x000061A8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000C, 
                        0x0000000C
                    }
                })
            }

            Return (Zero)
        }

        Method (_PCT, 0, NotSerialized)  // _PCT: Performance Control
        {
            Return (Package (0x02)
            {
                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x99,  // ....@...
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }, 

                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x10, 0x00, 0x00, 0x98,  // ........
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }
            })
        }

        Method (_PPC, 0, NotSerialized)  // _PPC: Performance Present Capabilities
        {
            Return (Zero)
        }

        Method (_PSD, 0, NotSerialized)  // _PSD: Power State Dependencies
        {
            If ((TYPE & 0x00000820))
            {
                Return (Package (0x01)
                {
                    Package (0x05)
                    {
                        0x05, 
                        0x00, 
                        0x00000000, 
                        0x000000FE, 
                        0x00000008
                    }
                })
            }

            Return (Zero)
        }

        Method (_CST, 0, NotSerialized)  // _CST: C-States
        {
            If (CSEN)
            {
                If ((MWOS && (TYPE & 0x0200)))
                {
                    Return (Package (0x04)
                    {
                        0x03, 
                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x00,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x01, 
                            0x0001, 
                            0x000003E8
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x10,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x02, 
                            0x0040, 
                            0x000001F4
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x20,  // ....... 
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x03, 
                            0x0060, 
                            0x0000015E
                        }
                    })
                }

                Return (Package (0x04)
                {
                    0x03, 
                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00,  // ........
                            /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x01, 
                        0x0001, 
                        0x000003E8
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x14,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x02, 
                        0x0040, 
                        0x000001F4
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x15,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x03, 
                        0x0060, 
                        0x0000015E
                    }
                })
            }

            Return (Zero)
        }
    }

    Scope (\_PR.CPU7)
    {
        Name (TYPE, 0x00000000)
        Name (PSEN, 0x00000001)
        Name (CSEN, 0x00000001)
        Name (MWOS, 0x00000001)
        Name (TSEN, 0x00000000)
        Method (_PDC, 1, NotSerialized)  // _PDC: Processor Driver Capabilities
        {
            CreateDWordField (Arg0, 0x08, CAPA)
            TYPE = CAPA /* \_PR_.CPU7._PDC.CAPA */
            CreateDWordField (Arg0, 0x00, REVS)
            CreateDWordField (Arg0, 0x04, SIZE)
            Local0 = SizeOf (Arg0)
            Local1 = (Local0 - 0x08)
            CreateField (Arg0, 0x40, (Local1 * 0x08), TEMP)
            Name (STS0, Buffer (0x04)
            {
                 0x00, 0x00, 0x00, 0x00                           // ....
            })
            Concatenate (STS0, TEMP, Local2)
            _OSC (ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */, REVS, SIZE, Local2)
        }

        Method (_OSC, 4, NotSerialized)  // _OSC: Operating System Capabilities
        {
            CreateDWordField (Arg3, 0x04, CAPA)
            TYPE = CAPA /* \_PR_.CPU7._OSC.CAPA */
            CreateDWordField (Arg3, 0x00, STS0)
            CreateDWordField (Arg3, 0x04, CAP0)
            CreateDWordField (Arg0, 0x00, IID0)
            CreateDWordField (Arg0, 0x04, IID1)
            CreateDWordField (Arg0, 0x08, IID2)
            CreateDWordField (Arg0, 0x0C, IID3)
            Name (UID0, ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */)
            CreateDWordField (Arg0, 0x00, EID0)
            CreateDWordField (Arg0, 0x04, EID1)
            CreateDWordField (Arg0, 0x08, EID2)
            CreateDWordField (Arg0, 0x0C, EID3)
            If (!(((IID0 == EID0) && (IID1 == EID1)) && ((
                IID2 == EID2) && (IID3 == EID3))))
            {
                STS0 [0x00] = 0x06
                Return (Arg3)
            }

            If ((Arg1 != 0x01))
            {
                STS0 [0x00] = 0x0A
                Return (Arg3)
            }

            If ((STS0 & 0x01))
            {
                CAP0 &= 0x0BFF
                Return (Arg3)
            }

            CAP0 &= 0x0BFF
            TYPE = CAP0 /* \_PR_.CPU7._OSC.CAP0 */
            Return (Arg3)
        }

        Method (_PSS, 0, NotSerialized)  // _PSS: Performance Supported States
        {
            If (PSEN)
            {
                Return (Package (0x0A)
                {
                    Package (0x06)
                    {
                        0x00000A65, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000015, 
                        0x00000015
                    }, 

                    Package (0x06)
                    {
                        0x00000A64, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000014, 
                        0x00000014
                    }, 

                    Package (0x06)
                    {
                        0x000009DF, 
                        0x000101D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000013, 
                        0x00000013
                    }, 

                    Package (0x06)
                    {
                        0x0000095A, 
                        0x0000EE48, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000012, 
                        0x00000012
                    }, 

                    Package (0x06)
                    {
                        0x000008D5, 
                        0x0000C350, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000011, 
                        0x00000011
                    }, 

                    Package (0x06)
                    {
                        0x00000850, 
                        0x0000AFC8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000010, 
                        0x00000010
                    }, 

                    Package (0x06)
                    {
                        0x000007CB, 
                        0x00009088, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000F, 
                        0x0000000F
                    }, 

                    Package (0x06)
                    {
                        0x00000746, 
                        0x000084D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000E, 
                        0x0000000E
                    }, 

                    Package (0x06)
                    {
                        0x000006C1, 
                        0x00006978, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000D, 
                        0x0000000D
                    }, 

                    Package (0x06)
                    {
                        0x0000063C, 
                        0x000061A8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000C, 
                        0x0000000C
                    }
                })
            }

            Return (Zero)
        }

        Method (_PCT, 0, NotSerialized)  // _PCT: Performance Control
        {
            Return (Package (0x02)
            {
                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x99,  // ....@...
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }, 

                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x10, 0x00, 0x00, 0x98,  // ........
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }
            })
        }

        Method (_PPC, 0, NotSerialized)  // _PPC: Performance Present Capabilities
        {
            Return (Zero)
        }

        Method (_PSD, 0, NotSerialized)  // _PSD: Power State Dependencies
        {
            If ((TYPE & 0x00000820))
            {
                Return (Package (0x01)
                {
                    Package (0x05)
                    {
                        0x05, 
                        0x00, 
                        0x00000000, 
                        0x000000FE, 
                        0x00000008
                    }
                })
            }

            Return (Zero)
        }

        Method (_CST, 0, NotSerialized)  // _CST: C-States
        {
            If (CSEN)
            {
                If ((MWOS && (TYPE & 0x0200)))
                {
                    Return (Package (0x04)
                    {
                        0x03, 
                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x00,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x01, 
                            0x0001, 
                            0x000003E8
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x10,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x02, 
                            0x0040, 
                            0x000001F4
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x20,  // ....... 
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x03, 
                            0x0060, 
                            0x0000015E
                        }
                    })
                }

                Return (Package (0x04)
                {
                    0x03, 
                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00,  // ........
                            /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x01, 
                        0x0001, 
                        0x000003E8
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x14,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x02, 
                        0x0040, 
                        0x000001F4
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x15,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x03, 
                        0x0060, 
                        0x0000015E
                    }
                })
            }

            Return (Zero)
        }
    }

    Scope (\_PR.CPU8)
    {
        Name (TYPE, 0x00000000)
        Name (PSEN, 0x00000001)
        Name (CSEN, 0x00000001)
        Name (MWOS, 0x00000001)
        Name (TSEN, 0x00000000)
        Method (_PDC, 1, NotSerialized)  // _PDC: Processor Driver Capabilities
        {
            CreateDWordField (Arg0, 0x08, CAPA)
            TYPE = CAPA /* \_PR_.CPU8._PDC.CAPA */
            CreateDWordField (Arg0, 0x00, REVS)
            CreateDWordField (Arg0, 0x04, SIZE)
            Local0 = SizeOf (Arg0)
            Local1 = (Local0 - 0x08)
            CreateField (Arg0, 0x40, (Local1 * 0x08), TEMP)
            Name (STS0, Buffer (0x04)
            {
                 0x00, 0x00, 0x00, 0x00                           // ....
            })
            Concatenate (STS0, TEMP, Local2)
            _OSC (ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */, REVS, SIZE, Local2)
        }

        Method (_OSC, 4, NotSerialized)  // _OSC: Operating System Capabilities
        {
            CreateDWordField (Arg3, 0x04, CAPA)
            TYPE = CAPA /* \_PR_.CPU8._OSC.CAPA */
            CreateDWordField (Arg3, 0x00, STS0)
            CreateDWordField (Arg3, 0x04, CAP0)
            CreateDWordField (Arg0, 0x00, IID0)
            CreateDWordField (Arg0, 0x04, IID1)
            CreateDWordField (Arg0, 0x08, IID2)
            CreateDWordField (Arg0, 0x0C, IID3)
            Name (UID0, ToUUID ("4077a616-290c-47be-9ebd-d87058713953") /* Unknown UUID */)
            CreateDWordField (Arg0, 0x00, EID0)
            CreateDWordField (Arg0, 0x04, EID1)
            CreateDWordField (Arg0, 0x08, EID2)
            CreateDWordField (Arg0, 0x0C, EID3)
            If (!(((IID0 == EID0) && (IID1 == EID1)) && ((
                IID2 == EID2) && (IID3 == EID3))))
            {
                STS0 [0x00] = 0x06
                Return (Arg3)
            }

            If ((Arg1 != 0x01))
            {
                STS0 [0x00] = 0x0A
                Return (Arg3)
            }

            If ((STS0 & 0x01))
            {
                CAP0 &= 0x0BFF
                Return (Arg3)
            }

            CAP0 &= 0x0BFF
            TYPE = CAP0 /* \_PR_.CPU8._OSC.CAP0 */
            Return (Arg3)
        }

        Method (_PSS, 0, NotSerialized)  // _PSS: Performance Supported States
        {
            If (PSEN)
            {
                Return (Package (0x0A)
                {
                    Package (0x06)
                    {
                        0x00000A65, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000015, 
                        0x00000015
                    }, 

                    Package (0x06)
                    {
                        0x00000A64, 
                        0x00013880, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000014, 
                        0x00000014
                    }, 

                    Package (0x06)
                    {
                        0x000009DF, 
                        0x000101D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000013, 
                        0x00000013
                    }, 

                    Package (0x06)
                    {
                        0x0000095A, 
                        0x0000EE48, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000012, 
                        0x00000012
                    }, 

                    Package (0x06)
                    {
                        0x000008D5, 
                        0x0000C350, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000011, 
                        0x00000011
                    }, 

                    Package (0x06)
                    {
                        0x00000850, 
                        0x0000AFC8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x00000010, 
                        0x00000010
                    }, 

                    Package (0x06)
                    {
                        0x000007CB, 
                        0x00009088, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000F, 
                        0x0000000F
                    }, 

                    Package (0x06)
                    {
                        0x00000746, 
                        0x000084D0, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000E, 
                        0x0000000E
                    }, 

                    Package (0x06)
                    {
                        0x000006C1, 
                        0x00006978, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000D, 
                        0x0000000D
                    }, 

                    Package (0x06)
                    {
                        0x0000063C, 
                        0x000061A8, 
                        0x0000000A, 
                        0x0000000A, 
                        0x0000000C, 
                        0x0000000C
                    }
                })
            }

            Return (Zero)
        }

        Method (_PCT, 0, NotSerialized)  // _PCT: Performance Control
        {
            Return (Package (0x02)
            {
                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x40, 0x00, 0x00, 0x99,  // ....@...
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }, 

                Buffer (0x11)
                {
                    /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x10, 0x00, 0x00, 0x98,  // ........
                    /* 0008 */  0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                    /* 0010 */  0x00                                             // .
                }
            })
        }

        Method (_PPC, 0, NotSerialized)  // _PPC: Performance Present Capabilities
        {
            Return (Zero)
        }

        Method (_PSD, 0, NotSerialized)  // _PSD: Power State Dependencies
        {
            If ((TYPE & 0x00000820))
            {
                Return (Package (0x01)
                {
                    Package (0x05)
                    {
                        0x05, 
                        0x00, 
                        0x00000000, 
                        0x000000FE, 
                        0x00000008
                    }
                })
            }

            Return (Zero)
        }

        Method (_CST, 0, NotSerialized)  // _CST: C-States
        {
            If (CSEN)
            {
                If ((MWOS && (TYPE & 0x0200)))
                {
                    Return (Package (0x04)
                    {
                        0x03, 
                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x00,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x01, 
                            0x0001, 
                            0x000003E8
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x10,  // ........
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x02, 
                            0x0040, 
                            0x000001F4
                        }, 

                        Package (0x04)
                        {
                            Buffer (0x11)
                            {
                                /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x01, 0x02, 0x01, 0x20,  // ....... 
                                /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                                /* 0010 */  0x00                                             // .
                            }, 

                            0x03, 
                            0x0060, 
                            0x0000015E
                        }
                    })
                }

                Return (Package (0x04)
                {
                    0x03, 
                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x00,  // ........
                            /* 0008 */  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x01, 
                        0x0001, 
                        0x000003E8
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x14,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x02, 
                        0x0040, 
                        0x000001F4
                    }, 

                    Package (0x04)
                    {
                        Buffer (0x11)
                        {
                            /* 0000 */  0x82, 0x0C, 0x00, 0x01, 0x08, 0x00, 0x00, 0x15,  // ........
                            /* 0008 */  0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79,  // .......y
                            /* 0010 */  0x00                                             // .
                        }, 

                        0x03, 
                        0x0060, 
                        0x0000015E
                    }
                })
            }

            Return (Zero)
        }
    }
}

