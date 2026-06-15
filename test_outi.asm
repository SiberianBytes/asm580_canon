; OUTI pseudo (Z80): one output step (HL) -> port C, HL++, B--
        ORG 0
        LXI H, data
        LXI B, 0101h
        OUTI
        HLT
data:   DB 0x42
