; Disasm phase 2: embedded data (skipped by JMP) + tail after HLT
        ORG 0
        JMP start
        DB 0xAA, 0x55, 0xFF
start:  NOP
        HLT
        DB 0x11, 0x22
