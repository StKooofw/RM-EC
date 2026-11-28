.syntax unified
.thumb
.section .text.dmmc02_fpu_register_matches,"ax",%progbits
.global dmmc02_fpu_register_matches
.type dmmc02_fpu_register_matches,%function
.thumb_func
dmmc02_fpu_register_matches:
    push {r4, r5, r6, lr}
    vpush {d8}
    mov r4, r0
    mov r5, r1
    cmp r4, #0
    bne 1f
    vmov.f64 d8, #1.0
    b 2f
1:
    vmov.f64 d8, #2.0
2:
    vadd.f64 d8, d8, d8
    bl dmmc02_fpu_handoff
    vstr d8, [r5]
    cmp r4, #0
    bne 3f
    vmov.f64 d0, #2.0
    b 4f
3:
    vmov.f64 d0, #4.0
4:
    vcmp.f64 d8, d0
    vmrs APSR_nzcv, FPSCR
    mov.w r0, #0
    it eq
    moveq r0, #1
    vpop {d8}
    pop {r4, r5, r6, pc}
.size dmmc02_fpu_register_matches, .-dmmc02_fpu_register_matches
.section .note.GNU-stack,"",%progbits
