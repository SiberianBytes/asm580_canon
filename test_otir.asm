; OTIR pseudo (Z80): repeat output until B=0
        ORG 0
        LXI H, data
        LXI B, 0201h
        OTIR
        HLT
data:   DB 0xAA, 0x55
