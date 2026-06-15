; LDI pseudo (Z80): one block-transfer step HL/DE/BC
        ORG 0
        LXI H, data
        LXI D, dest
        LXI B, 1
        LDI
        HLT
data:   DB 0x42
dest:   DS 1
