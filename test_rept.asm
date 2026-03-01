; Test REPT/ENDR and \@
        ORG 0
        JMP start
        REPT 3
        NOP
        ENDR
        REPT 2
        DB \@
        ENDR
start:
        HLT
        END
