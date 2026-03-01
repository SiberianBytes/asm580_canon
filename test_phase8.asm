; Test HIGH, LOW, expressions, .WARN
        ORG 0
ADDR    EQU 0x1234
        LXI B, ADDR
        MVI A, LOW(ADDR)
        LXI H, ADDR + 1
        MVI B, ADDR % 256
        .WARN "custom warning"
        HLT
