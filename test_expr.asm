; Expression operators: HIGH/LOW, shifts, bitwise, DEFINED
        ORG 0
        DB LOW(0xABCD)
        DB HIGH(0xABCD)
        DB 1 << 4 + 3
        DB 0xFF ^ 0xFF
        DB DEFINED(MISSING)
        DB DEFINED(HERE)
HERE:   HLT
