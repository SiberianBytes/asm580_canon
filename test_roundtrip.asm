; Roundtrip disasm smoke: representative 8080 opcodes
        ORG 0
        JMP start
        NOP
        MVI A,42
        OUT 3
        IN 5
start:  CALL sub
        HLT
sub:    RET
        END
