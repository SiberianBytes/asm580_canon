; Simple backward branch loop
        ORG 0
loop:   INR B
        JNZ loop
        HLT
