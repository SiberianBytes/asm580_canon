; CPIR pseudo (Z80): repeat compare until BC=0 or match
        ORG 0
        LXI H, data
        LXI B, 2
        MVI A, 0x55
        CPIR
        HLT
data:   DB 0xAA, 0x55
