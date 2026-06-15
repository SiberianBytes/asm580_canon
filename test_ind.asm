; IND pseudo (Z80): one backward input step port C -> (HL), HL--, B--
        ORG 0
        LXI H, buf
        LXI B, 0101h
        IND
        HLT
buf:    DS 1
