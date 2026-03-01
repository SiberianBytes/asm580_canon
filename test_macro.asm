; Test MACRO/ENDM with parameters and LOCAL
        ORG 0
        JMP start

; Macro with two params
PUSH2   MACRO R1, R2
        PUSH R1
        PUSH R2
        ENDM

; Macro with LOCAL labels
WAIT    MACRO count
        LOCAL again
        MVI A, count
again:  DCR A
        JNZ again
        ENDM

; Macro with \@ (invocation counter)
LABELX  MACRO
        LOCAL L
L:      NOP
        ENDM

start:
        PUSH2 B, D
        WAIT 10
        LABELX
        LABELX
        HLT
        END
