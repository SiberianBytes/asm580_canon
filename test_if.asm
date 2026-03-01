; Test #if extended expressions and IF/ELSE/ENDIF
#define A 1
#define B 0
#define N 5
        ORG 0
;#if defined(A) && !defined(B)
;#if N * 2 > 5
#if defined(A) && (N >= 3)
        NOP
#else
        DB 1
#endif
        IF 1
        NOP
        ELSE
        DB 2
        ENDIF
        IF 0
        DB 3
        ELSE
        NOP
        ENDIF
        HLT
        END
