; INI pseudo (Z80): one input step port C -> (HL), HL++, B--
        ORG 0
        LXI H, buf
        LXI B, 0101h
        INI
        HLT
buf:    DS 1
