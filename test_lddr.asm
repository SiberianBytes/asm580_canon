; LDDR pseudo (Z80): HL=src, DE=dst, BC=count, decrement pointers
        ORG 0
        LXI H, data+1
        LXI D, dest+1
        LXI B, 2
        LDDR
        HLT
data:   DB 0xAA, 0x55
dest:   DS 2
