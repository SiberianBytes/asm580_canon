; Unbalanced PUSH/POP for --subs stack=warn
        ORG 0
        CALL bad
        HLT
bad:    PUSH B
        PUSH D
        POP B
        RET
