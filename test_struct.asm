; STRUCT/ENDS: template fields, instance reserve, field offsets in expressions
STRUCT Point
x       WORD
y       WORD
ENDS

        ORG 0
buf     STRUCT Point
        LXI H, buf+Point.y
        MVI A, Point.x
        HLT
