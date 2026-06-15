; OUTD pseudo (Z80): one backward output step (HL) -> port C, HL--, B--
        ORG 0
        LXI H, data
        LXI B, 0101h
        OUTD
        HLT
data:   DB 0x42
