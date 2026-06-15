; @F/@B local labels
        ORG 0
        JMP start
        JMP @F
@F:
        DB 1
@F:
        DB 2
start:
        DB 3
        HLT