; Test warnings: unused label and jump to 0
        ORG 0
        JMP start
unused_label:
        NOP
start:  HLT
        END
