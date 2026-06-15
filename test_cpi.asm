; CPI pseudo (Z80): one compare/search step HL/BC, A=byte to find
        ORG 0
        LXI H, data
        LXI B, 1
        MVI A, 0x42
        CPI
        HLT
data:   DB 0x42
