; Test EQU and options
        ORG 0
VAL     EQU 100
        LXI B, VAL
        MVI A, VAL
LABEL:  EQU 42
        LXI H, LABEL
        HLT
