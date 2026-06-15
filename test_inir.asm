; INIR pseudo (Z80): repeat input until B=0
        ORG 0
        LXI H, buf
        LXI B, 0201h
        INIR
        HLT
buf:    DS 2
