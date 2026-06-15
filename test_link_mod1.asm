; Module 1: imports external_label from mod2
        ORG 0
        PUBLIC start
        EXTRN external_label
start:  LXI H, external_label
        HLT
        END
