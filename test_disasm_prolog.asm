; CALL target with PUSH/POP prolog/epilog
        ORG 0
        CALL sub
        HLT
sub:    PUSH B
        POP B
        RET
