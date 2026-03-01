; Test SECTION and ALIGN
        ORG 0
        SECTION CODE
        JMP start
        ALIGN 4
lab1:   NOP
        SECTION DATA
        DB 1, 2, 3
        SECTION CODE
start:  HLT
        END
