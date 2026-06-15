; Disasm: prefix bytes are data unless --entry skips them
        ORG 0
        DB 0xAA, 0x55
start:  NOP
        HLT
