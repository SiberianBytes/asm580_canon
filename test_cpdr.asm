; CPDR pseudo (Z80): repeat backward compare until BC=0 or match
        ORG 0
        LXI H, data+1
        LXI B, 2
        MVI A, 0xAA
        CPDR
        HLT
data:   DB 0x55, 0xAA
