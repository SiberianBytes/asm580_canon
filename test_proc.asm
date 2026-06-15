; PROC/ENDP: no-op structure directives
        ORG 0
        JMP start
foo     PROC
        NOP
foo     ENDP
start:
        HLT