; MAP smoke: CODE at 0..4, DATA tail (see test_disasm_sections.map)
        ORG 0
top:    INR B
        JNZ top
        HLT
        DB 0xDE, 0xAD, 0xBE, 0xEF
