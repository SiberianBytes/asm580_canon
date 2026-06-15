; OUTDR pseudo (Z80): repeat backward output until B=0
        ORG 0
        LXI H, data+1
        LXI B, 0201h
        OUTDR
        HLT
data:   DB 0xAA, 0x55
