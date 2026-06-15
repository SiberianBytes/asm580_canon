; IRP / IRPC: repeat body per argument or per character
        ORG 0
        JMP start
        IRP X, 1, 2, 3
        DB X
        ENDM
        IRPC C, "AB"
        DB C
        ENDM
start:
        HLT
