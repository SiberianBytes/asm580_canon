; Z80-style LD pseudo -> canonical 8080 (DS-Cf phase 19.2)
        ORG 0
        LD A,(BC)
        LD A,(DE)
        LD (BC),A
        LD (DE),A
        HLT
