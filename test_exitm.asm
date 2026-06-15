; EXITM: stop macro expansion; lines after EXITM are skipped
        ORG 0
        JMP start
put1    MACRO val
        DB val
        EXITM
        DB 99
        ENDM
start:
        put1 42
        HLT