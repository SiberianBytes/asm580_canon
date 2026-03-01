; Test PUBLIC and EXTRN
        ORG 0
        PUBLIC start, val
        EXTRN external_label
        JMP start
val     EQU 42
start:  LXI B, external_label
        HLT
        END
