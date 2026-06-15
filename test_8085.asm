; i8085 instruction smoke (REF golden)
        ORG 0
        DSUB
        ARHL
        RDEL
        LDHI 1
        LDSI 2
        RSTV
        LHLX
        SHLX
        RIM
        SIM
        JNX5 start
        JX5 start
start:
        HLT
        END
