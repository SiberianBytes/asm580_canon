; Test PUBLIC - symbol must be defined
        ORG 0
        PUBLIC start, not_defined
start:  NOP
        HLT
        END
