; INDR pseudo (Z80): repeat backward input until B=0
        ORG 0
        LXI H, buf+1
        LXI B, 0201h
        INDR
        HLT
buf:    DS 2
