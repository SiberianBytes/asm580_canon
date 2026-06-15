; LDIR pseudo (Z80): HL=src, DE=dst, BC=byte count
        ORG 0
        LXI H, data
        LXI D, dest
        LXI B, 2
        LDIR
        HLT
data:   DB 0xAA, 0x55
dest:   DS 2
