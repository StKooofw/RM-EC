.syntax unified
.thumb
.global board_c_fpu_check
.type board_c_fpu_check,%function
.thumb_func
board_c_fpu_check:
    push {r4, lr}
    vpush {d8}
    add r4, r0, #1
    vmov s16, r4
    vcvt.f32.u32 s16, s16
    vadd.f32 s16, s16, s16
    movs r0, #2
    bl vTaskDelay
    vcvt.u32.f32 s16, s16
    vmov r1, s16
    movs r0, #0
    cmp r1, r4, lsl #1
    it eq
    moveq r0, #1
    vpop {d8}
    pop {r4, pc}
.size board_c_fpu_check, .-board_c_fpu_check
.section .note.GNU-stack,"",%progbits
