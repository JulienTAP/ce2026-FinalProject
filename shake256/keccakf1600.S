/* High-speed Ultra-Compact Bit-Interleaved Keccak-f[1600] for Arm Cortex-M4 (Armv7E-M).
 *
 * Techniques implemented:
 *   1. Bit-Interleaving (18-instr pkhbt/pkhtb + 4x swapmove, pipelined ldrb)
 *   2. Half-Plane Processing (25 true-even words, then 25 true-odd words)
 *   3. Round-Invariant Fixed-Point Lazy Rotation (0 explicit RORs/round)
 *   4. Early Parity (fused theta_c inside chi, eliminating 23*50 loads)
 *   5. Maximum 16-bit Thumb-2 density inside .Lround + 16-byte Flash line alignment
 *      (zero FPU spills, optimal per-row chi schedule for 16-bit bics/eors, 6B Iota)
 *   6. Persistent IR sponge helpers (absorb/squeeze convert only rate lanes)
 *
 * Fixed-point 16-bit Thumb hits/round: 14 (A^D=8, chi=4, bics=2)
 * Single rolled round body (no round unrolling), strictly constant-time.
 */

    .syntax unified
    .cpu cortex-m4
    .thumb

.macro swapmove a, b, t, mask, n
    eor     \t, \b, \a, lsr #\n
    and     \t, \t, #\mask
    eor     \b, \b, \t
    eor     \a, \a, \t, lsl #\n
.endm

.macro interleave18 lo, hi, e, o, t
    pkhtb   \o, \hi, \lo, asr #16
    pkhbt   \e, \lo, \hi, lsl #16
    swapmove \e, \o, \t, 0x00FF00FF, 8
    swapmove \e, \o, \t, 0x0F0F0F0F, 4
    swapmove \e, \o, \t, 0x33333333, 2
    swapmove \e, \o, \t, 0x55555555, 1
.endm

.macro deinterleave18 e, o, lo, hi, t
    swapmove \e, \o, \t, 0x55555555, 1
    swapmove \e, \o, \t, 0x33333333, 2
    swapmove \e, \o, \t, 0x0F0F0F0F, 4
    swapmove \e, \o, \t, 0x00FF00FF, 8
    pkhbt   \lo, \e, \o, lsl #16
    pkhtb   \hi, \o, \e, asr #16
.endm

    .text
    .global KeccakF1600_StatePermute_ir
    .type KeccakF1600_StatePermute_ir, %function
    .balign 4
KeccakF1600_StatePermute_ir:
    push    {r4-r11, lr}
    sub     sp, #272
    add     r1, sp, #72
    bl      .Lpermute_ir_body
    add     sp, #272
    pop     {r4-r11, pc}
    .size KeccakF1600_StatePermute_ir, . - KeccakF1600_StatePermute_ir

    .balign 4
.Lpermute_ir_body:
    str     lr, [sp, #68]
    adr     lr, .Lrc_ir
    add     r2, lr, #192
    str     r2, [sp, #60]
    /* Round-0 initial column parities: Ce[0..4] -> [sp+40..56], Co[0..4] -> r8..r12 */
    ldr     r2, [r0, #0]
    ldr     r3, [r0, #4]
    ldr     r4, [r0, #8]
    ldr     r5, [r0, #12]
    ldr     r6, [r0, #16]
    ldr     r7, [r0, #20]
    ldr     r8, [r0, #24]
    ldr     r9, [r0, #28]
    ldr     r10, [r0, #32]
    ldr     r11, [r0, #36]
    eor     r2, r2, r7, ror #18
    eor     r3, r3, r8, ror #10
    eor     r4, r4, r9, ror #8
    eor     r5, r5, r10, ror #9
    eor     r6, r6, r11, ror #23
    ldr     r7, [r0, #40]
    ldr     r8, [r0, #44]
    ldr     r9, [r0, #48]
    ldr     r10, [r0, #52]
    ldr     r11, [r0, #56]
    eor     r2, r2, r7, ror #31
    eor     r3, r3, r8, ror #29
    eor     r4, r4, r9, ror #10
    eor     r5, r5, r10, ror #28
    eor     r6, r6, r11, ror #23
    ldr     r7, [r0, #60]
    ldr     r8, [r0, #64]
    ldr     r9, [r0, #68]
    ldr     r10, [r0, #72]
    ldr     r11, [r0, #76]
    eor     r2, r2, r7, ror #28
    eor     r3, r3, r8, ror #2
    eor     r4, r4, r9, ror #17
    eor     r5, r5, r10, ror #14
    eor     r6, r6, r11, ror #4
    ldr     r7, [r0, #80]
    ldr     r8, [r0, #84]
    ldr     r9, [r0, #88]
    ldr     r10, [r0, #92]
    ldr     r11, [r0, #96]
    eor     r2, r2, r7, ror #13
    eor     r3, r3, r8, ror #15
    eor     r4, r4, r9, ror #22
    eor     r5, r5, r10, ror #21
    eor     r6, r6, r11, ror #21
    str     r2, [sp, #40]
    str     r3, [sp, #44]
    str     r4, [sp, #48]
    str     r5, [sp, #52]
    str     r6, [sp, #56]
    ldr     r8, [r0, #100]
    ldr     r9, [r0, #104]
    ldr     r10, [r0, #108]
    ldr     r11, [r0, #112]
    ldr     r12, [r0, #116]
    ldr     r2, [r0, #120]
    ldr     r3, [r0, #124]
    ldr     r4, [r0, #128]
    ldr     r5, [r0, #132]
    ldr     r6, [r0, #136]
    eor     r8, r8, r2, ror #31
    eor     r9, r9, r3, ror #10
    eor     r10, r10, r4, ror #8
    eor     r11, r11, r5, ror #22
    eor     r12, r12, r6, ror #4
    ldr     r2, [r0, #140]
    ldr     r3, [r0, #144]
    ldr     r4, [r0, #148]
    ldr     r5, [r0, #152]
    ldr     r6, [r0, #156]
    eor     r8, r8, r2, ror #12
    eor     r9, r9, r3, ror #29
    eor     r10, r10, r4, ror #29
    eor     r11, r11, r5, ror #28
    eor     r12, r12, r6, ror #23
    ldr     r2, [r0, #160]
    ldr     r3, [r0, #164]
    ldr     r4, [r0, #168]
    ldr     r5, [r0, #172]
    ldr     r6, [r0, #176]
    eor     r8, r8, r2, ror #9
    eor     r9, r9, r3, ror #2
    eor     r10, r10, r4, ror #4
    eor     r11, r11, r5, ror #27
    eor     r12, r12, r6, ror #17
    ldr     r2, [r0, #180]
    ldr     r3, [r0, #184]
    ldr     r4, [r0, #188]
    ldr     r5, [r0, #192]
    ldr     r6, [r0, #196]
    eor     r8, r8, r2, ror #13
    eor     r9, r9, r3, ror #15
    eor     r10, r10, r4, ror #22
    eor     r11, r11, r5, ror #13
    eor     r12, r12, r6, ror #21

    .balign 16
.Lround:
    /* Theta_d: Ce[0..4] from [sp+40..56] -> r2..r6 (16-bit); Co[0..4] in r8..r12 */
    ldr     r2, [sp, #40]
    ldr     r3, [sp, #44]
    ldr     r4, [sp, #48]
    ldr     r5, [sp, #52]
    ldr     r6, [sp, #56]
    eor     r7, r6, r9, ror #21
    str     r7, [sp, #0]
    eor     r7, r10, r2, ror #10
    str     r7, [sp, #4]
    eor     r7, r3, r11, ror #29
    str     r7, [sp, #8]
    eor     r7, r4, r12, ror #9
    str     r7, [sp, #12]
    eor     r7, r5, r8, ror #9
    str     r7, [sp, #16]
    eor     r7, r12, r3, ror #2
    str     r7, [sp, #20]
    eor     r7, r4, r8, ror #10
    str     r7, [sp, #24]
    eor     r7, r9, r5, ror #10
    str     r7, [sp, #28]
    eor     r7, r10, r6, ror #9
    str     r7, [sp, #32]
    eor     r7, r11, r2, ror #22
    str     r7, [sp, #36]

    /* Half-Pass (Even): B0..B4 in r2..r6, scratch r7, C_next in r8..r12 */
    ldr     r2, [r0, #0]
    ldr     r7, [sp, #0]
    ldr     r3, [r0, #24]
    eors    r2, r2, r7
    ldr     r7, [sp, #4]
    ldr     r4, [r0, #148]
    eors    r3, r3, r7
    ldr     r7, [sp, #28]
    ldr     r5, [r0, #172]
    eor     r4, r7, r4, ror #30
    ldr     r7, [sp, #32]
    ldr     r6, [r0, #96]
    eor     r5, r7, r5, ror #14
    ldr     r7, [sp, #16]
    eor     r6, r7, r6, ror #21
    bic     r7, r5, r4, ror #20
    eor     r7, r7, r3, ror #20
    str     r7, [r1, #4]
    mov     r9, r7
    bic     r7, r6, r5, ror #19
    eor     r7, r4, r7, ror #25
    str     r7, [r1, #8]
    mov     r10, r7
    bic     r7, r2, r6, ror #25
    eor     r7, r7, r5, ror #12
    str     r7, [r1, #12]
    mov     r11, r7
    bic     r7, r3, r2
    eor     r7, r7, r6, ror #25
    str     r7, [r1, #16]
    mov     r12, r7
    bics    r4, r4, r3
    eors    r4, r4, r2
    ldr     r2, [lr], #4
    eors    r4, r4, r2
    str     r4, [r1, #0]
    mov     r8, r4
    ldr     r2, [r0, #12]
    ldr     r7, [sp, #12]
    ldr     r3, [r0, #36]
    eors    r2, r2, r7
    ldr     r7, [sp, #16]
    ldr     r4, [r0, #140]
    eor     r3, r7, r3, ror #23
    ldr     r7, [sp, #20]
    ldr     r5, [r0, #164]
    eor     r4, r7, r4, ror #12
    ldr     r7, [sp, #24]
    ldr     r6, [r0, #188]
    eor     r5, r7, r5, ror #24
    ldr     r7, [sp, #28]
    eor     r6, r7, r6, ror #23
    bic     r7, r4, r3, ror #14
    eor     r7, r2, r7, ror #22
    str     r7, [r1, #20]
    eor     r8, r8, r7, ror #18
    bic     r7, r5, r4, ror #31
    eor     r7, r3, r7, ror #19
    str     r7, [r1, #24]
    eor     r9, r9, r7, ror #10
    bic     r7, r6, r5, ror #18
    eor     r7, r4, r7, ror #15
    str     r7, [r1, #28]
    eor     r10, r10, r7, ror #8
    bic     r7, r2, r6, ror #5
    eor     r7, r5, r7, ror #9
    str     r7, [r1, #32]
    eor     r11, r11, r7, ror #9
    bic     r7, r3, r2, ror #28
    eor     r7, r6, r7, ror #31
    str     r7, [r1, #36]
    eor     r12, r12, r7, ror #23
    ldr     r2, [r0, #104]
    ldr     r7, [sp, #24]
    ldr     r3, [r0, #28]
    eor     r2, r7, r2, ror #22
    ldr     r7, [sp, #8]
    ldr     r4, [r0, #152]
    eor     r3, r7, r3, ror #28
    ldr     r7, [sp, #32]
    ldr     r5, [r0, #76]
    eor     r4, r7, r4, ror #15
    ldr     r7, [sp, #16]
    ldr     r6, [r0, #80]
    eor     r5, r7, r5, ror #4
    ldr     r7, [sp, #0]
    eor     r6, r7, r6, ror #13
    bic     r7, r4, r3, ror #31
    eor     r7, r2, r7, ror #11
    str     r7, [r1, #40]
    eor     r8, r8, r7, ror #31
    bic     r7, r5, r4, ror #14
    eor     r7, r3, r7, ror #19
    str     r7, [r1, #44]
    eor     r9, r9, r7, ror #29
    bic     r7, r6, r5, ror #5
    eor     r7, r4, r7, ror #13
    str     r7, [r1, #48]
    eor     r10, r10, r7, ror #10
    bic     r7, r2, r6, ror #24
    eor     r7, r5, r7, ror #3
    str     r7, [r1, #52]
    eor     r11, r11, r7, ror #28
    bic     r7, r3, r2, ror #22
    eor     r7, r6, r7, ror #18
    str     r7, [r1, #56]
    eor     r12, r12, r7, ror #23
    ldr     r2, [r0, #116]
    ldr     r7, [sp, #36]
    ldr     r3, [r0, #20]
    eors    r2, r2, r7
    ldr     r7, [sp, #0]
    ldr     r4, [r0, #44]
    eor     r3, r7, r3, ror #18
    ldr     r7, [sp, #4]
    ldr     r5, [r0, #168]
    eor     r4, r7, r4, ror #19
    ldr     r7, [sp, #28]
    ldr     r6, [r0, #92]
    eor     r5, r7, r5, ror #5
    ldr     r7, [sp, #12]
    eor     r6, r7, r6, ror #21
    bic     r7, r4, r3, ror #29
    eor     r7, r2, r7, ror #21
    str     r7, [r1, #60]
    eor     r8, r8, r7, ror #28
    bic     r7, r5, r4, ror #3
    eors    r7, r7, r3
    str     r7, [r1, #64]
    eor     r9, r9, r7, ror #2
    bic     r7, r6, r5, ror #10
    eor     r7, r4, r7, ror #19
    str     r7, [r1, #68]
    eor     r10, r10, r7, ror #17
    bic     r7, r2, r6, ror #8
    eor     r7, r5, r7, ror #14
    str     r7, [r1, #72]
    eor     r11, r11, r7, ror #14
    bic     r7, r3, r2, ror #14
    eor     r7, r6, r7, ror #10
    str     r7, [r1, #76]
    eor     r12, r12, r7, ror #4
    ldr     r2, [r0, #8]
    ldr     r7, [sp, #8]
    ldr     r3, [r0, #132]
    eor     r2, r7, r2, ror #20
    ldr     r7, [sp, #32]
    ldr     r4, [r0, #156]
    eor     r3, r7, r3, ror #9
    ldr     r7, [sp, #36]
    ldr     r5, [r0, #160]
    eor     r4, r7, r4, ror #23
    ldr     r7, [sp, #20]
    ldr     r6, [r0, #84]
    eor     r5, r7, r5, ror #9
    ldr     r7, [sp, #4]
    eor     r6, r7, r6, ror #5
    bic     r7, r4, r3, ror #5
    eor     r7, r2, r7, ror #9
    str     r7, [r1, #80]
    eor     r7, r8, r7, ror #13
    str     r7, [sp, #40]
    bic     r7, r5, r4, ror #1
    eor     r7, r3, r7, ror #26
    str     r7, [r1, #84]
    eor     r7, r9, r7, ror #15
    str     r7, [sp, #44]
    bic     r7, r2, r6, ror #8
    eor     r7, r5, r7, ror #24
    str     r7, [r1, #92]
    eor     r7, r11, r7, ror #21
    str     r7, [sp, #52]
    bic     r7, r3, r2, ror #18
    eor     r7, r6, r7, ror #6
    str     r7, [r1, #96]
    eor     r7, r12, r7, ror #21
    str     r7, [sp, #56]
    bics    r6, r6, r5
    eor     r7, r4, r6, ror #31
    str     r7, [r1, #88]
    eor     r7, r10, r7, ror #22
    str     r7, [sp, #48]

    /* Half-Pass (Odd): B0..B4 in r2..r6, scratch r7, C_next in r8..r12 */
    adds    r1, r1, #100
    ldr     r2, [r0, #100]
    ldr     r7, [sp, #20]
    ldr     r3, [r0, #124]
    eors    r2, r2, r7
    ldr     r7, [sp, #24]
    ldr     r4, [r0, #48]
    eors    r3, r3, r7
    ldr     r7, [sp, #8]
    ldr     r5, [r0, #72]
    eor     r4, r7, r4, ror #30
    ldr     r7, [sp, #12]
    ldr     r6, [r0, #196]
    eor     r5, r7, r5, ror #14
    ldr     r7, [sp, #36]
    eor     r6, r7, r6, ror #21
    bic     r7, r5, r4, ror #1
    eor     r7, r7, r3, ror #20
    str     r7, [r1, #4]
    mov     r9, r7
    bic     r7, r6, r5, ror #19
    eor     r7, r4, r7, ror #12
    str     r7, [r1, #8]
    mov     r10, r7
    bic     r7, r2, r6, ror #25
    eor     r7, r7, r5, ror #12
    str     r7, [r1, #12]
    mov     r11, r7
    bic     r7, r3, r2
    eor     r7, r7, r6, ror #25
    str     r7, [r1, #16]
    mov     r12, r7
    bic     r7, r4, r3, ror #19
    eor     r7, r2, r7, ror #13
    ldr     r2, [lr], #4
    eors    r7, r7, r2
    str     r7, [r1, #0]
    mov     r8, r7
    ldr     r2, [r0, #112]
    ldr     r7, [sp, #32]
    ldr     r3, [r0, #136]
    eor     r2, r7, r2, ror #19
    ldr     r7, [sp, #36]
    ldr     r4, [r0, #40]
    eor     r3, r7, r3, ror #4
    ldr     r7, [sp, #0]
    ldr     r5, [r0, #64]
    eor     r4, r7, r4, ror #31
    ldr     r7, [sp, #4]
    ldr     r6, [r0, #88]
    eor     r5, r7, r5, ror #24
    ldr     r7, [sp, #8]
    eor     r6, r7, r6, ror #10
    bic     r7, r4, r3, ror #1
    eor     r7, r2, r7, ror #22
    str     r7, [r1, #20]
    eor     r8, r8, r7, ror #31
    bic     r7, r5, r4, ror #31
    eors    r7, r7, r3
    str     r7, [r1, #24]
    eor     r9, r9, r7, ror #10
    bic     r7, r6, r5, ror #18
    eor     r7, r4, r7, ror #15
    str     r7, [r1, #28]
    eor     r10, r10, r7, ror #8
    bic     r7, r2, r6, ror #5
    eor     r7, r5, r7, ror #9
    str     r7, [r1, #32]
    eor     r11, r11, r7, ror #22
    bic     r7, r3, r2, ror #9
    eor     r7, r6, r7, ror #18
    str     r7, [r1, #36]
    eor     r12, r12, r7, ror #4
    ldr     r2, [r0, #4]
    ldr     r7, [sp, #4]
    ldr     r3, [r0, #128]
    eor     r2, r7, r2, ror #22
    ldr     r7, [sp, #28]
    ldr     r4, [r0, #52]
    eor     r3, r7, r3, ror #9
    ldr     r7, [sp, #12]
    ldr     r5, [r0, #176]
    eor     r4, r7, r4, ror #28
    ldr     r7, [sp, #36]
    ldr     r6, [r0, #180]
    eor     r5, r7, r5, ror #17
    ldr     r7, [sp, #20]
    eor     r6, r7, r6, ror #13
    bic     r7, r4, r3, ror #31
    eor     r7, r2, r7, ror #30
    str     r7, [r1, #40]
    eor     r8, r8, r7, ror #12
    bic     r7, r5, r4, ror #14
    eor     r7, r3, r7, ror #19
    str     r7, [r1, #44]
    eor     r9, r9, r7, ror #29
    bic     r7, r6, r5, ror #5
    eor     r7, r4, r7, ror #13
    str     r7, [r1, #48]
    eor     r10, r10, r7, ror #29
    bic     r7, r2, r6, ror #11
    eor     r7, r5, r7, ror #16
    str     r7, [r1, #52]
    eor     r11, r11, r7, ror #28
    bic     r7, r3, r2, ror #3
    eor     r7, r6, r7, ror #18
    str     r7, [r1, #56]
    eor     r12, r12, r7, ror #23
    ldr     r2, [r0, #16]
    ldr     r7, [sp, #16]
    ldr     r3, [r0, #120]
    eors    r2, r2, r7
    ldr     r7, [sp, #20]
    ldr     r4, [r0, #144]
    eor     r3, r7, r3, ror #31
    ldr     r7, [sp, #24]
    ldr     r5, [r0, #68]
    eor     r4, r7, r4, ror #19
    ldr     r7, [sp, #8]
    ldr     r6, [r0, #192]
    eor     r5, r7, r5, ror #5
    ldr     r7, [sp, #32]
    eors    r6, r6, r7
    bic     r7, r4, r3, ror #29
    eor     r7, r2, r7, ror #8
    str     r7, [r1, #60]
    eor     r8, r8, r7, ror #9
    bic     r7, r5, r4, ror #22
    eor     r7, r3, r7, ror #13
    str     r7, [r1, #64]
    eor     r9, r9, r7, ror #2
    bic     r7, r6, r5, ror #10
    eors    r7, r7, r4
    str     r7, [r1, #68]
    eor     r10, r10, r7, ror #4
    bic     r7, r2, r6, ror #8
    eor     r7, r5, r7, ror #14
    str     r7, [r1, #72]
    eor     r11, r11, r7, ror #27
    bic     r7, r3, r2, ror #27
    eor     r7, r6, r7, ror #29
    str     r7, [r1, #76]
    eor     r12, r12, r7, ror #17
    ldr     r2, [r0, #108]
    ldr     r7, [sp, #28]
    ldr     r3, [r0, #32]
    eor     r2, r7, r2, ror #1
    ldr     r7, [sp, #12]
    ldr     r4, [r0, #56]
    eor     r3, r7, r3, ror #9
    ldr     r7, [sp, #16]
    ldr     r5, [r0, #60]
    eor     r4, r7, r4, ror #23
    ldr     r7, [sp, #0]
    ldr     r6, [r0, #184]
    eor     r5, r7, r5, ror #28
    ldr     r7, [sp, #24]
    eor     r6, r7, r6, ror #5
    bic     r7, r4, r3, ror #24
    eor     r7, r2, r7, ror #22
    str     r7, [r1, #80]
    eor     r8, r8, r7, ror #13
    bic     r7, r5, r4, ror #1
    eor     r7, r3, r7, ror #7
    str     r7, [r1, #84]
    eor     r9, r9, r7, ror #15
    bic     r7, r6, r5, ror #13
    eor     r7, r4, r7, ror #18
    str     r7, [r1, #88]
    eor     r10, r10, r7, ror #22
    bic     r7, r2, r6, ror #8
    eor     r7, r7, r5, ror #21
    str     r7, [r1, #92]
    eor     r11, r11, r7, ror #13
    bic     r7, r3, r2, ror #18
    eor     r7, r6, r7, ror #6
    str     r7, [r1, #96]
    eor     r12, r12, r7, ror #21

    /* Ping-pong pointer swap r0 <-> (r1 - 100); lr already advanced +8 by Iota */
    mov     r7, r0
    sub     r0, r1, #100
    mov     r1, r7
    ldr     r2, [sp, #60]
    cmp     lr, r2
    bne     .Lround
    ldr     pc, [sp, #68]

    .global KeccakF1600_StatePermute
    .type KeccakF1600_StatePermute, %function
    .balign 4
KeccakF1600_StatePermute:
    push    {r4-r11, lr}
    sub     sp, #272
    str     r0, [sp, #64]
    add     r1, sp, #72
    adr     r2, .Lrot_fe
    adr     r3, .Lrot_fo
    movs    r4, #25
    .balign 16
.Lto_ir:
    ldrd    r5, r6, [r0], #8
    ldrb    r10, [r2], #1
    ldrb    r11, [r3], #1
    interleave18 r5, r6, r7, r8, r9
    ror     r7, r7, r10
    ror     r8, r8, r11
    str     r7, [r1]
    str     r8, [r1, #100]
    adds    r1, r1, #4
    subs    r4, r4, #1
    bne     .Lto_ir

    add     r0, sp, #72
    ldr     r1, [sp, #64]
    bl      .Lpermute_ir_body

    add     r0, sp, #72
    ldr     r1, [sp, #64]
    adr     r2, .Lrot_fe_inv
    adr     r3, .Lrot_fo_inv
    movs    r4, #25
    .balign 16
.Lfrom_ir:
    ldr     r7, [r0]
    ldr     r8, [r0, #100]
    ldrb    r10, [r2], #1
    ldrb    r11, [r3], #1
    adds    r0, r0, #4
    ror     r7, r7, r10
    ror     r8, r8, r11
    deinterleave18 r7, r8, r5, r6, r9
    strd    r5, r6, [r1], #8
    subs    r4, r4, #1
    bne     .Lfrom_ir

    add     sp, #272
    pop     {r4-r11, pc}
    .size KeccakF1600_StatePermute, . - KeccakF1600_StatePermute

    .global keccak_absorb_lanes_ir
    .type keccak_absorb_lanes_ir, %function
    .balign 4
keccak_absorb_lanes_ir:
    push    {r4-r11, lr}
    adr     r3, .Lrot_fe
    adr     r4, .Lrot_fo
    .balign 16
.Labs_loop:
    ldr     r5, [r1], #4
    ldr     r6, [r1], #4
    ldrb    r11, [r3], #1
    ldrb    lr, [r4], #1
    interleave18 r5, r6, r7, r8, r9
    ldr     r10, [r0]
    ror     r7, r7, r11
    eor     r10, r10, r7
    str     r10, [r0]
    ldr     r10, [r0, #100]
    ror     r8, r8, lr
    eor     r10, r10, r8
    str     r10, [r0, #100]
    adds    r0, r0, #4
    subs    r2, r2, #1
    bne     .Labs_loop
    pop     {r4-r11, pc}
    .size keccak_absorb_lanes_ir, . - keccak_absorb_lanes_ir

    .global keccak_squeeze_lanes_ir
    .type keccak_squeeze_lanes_ir, %function
    .balign 4
keccak_squeeze_lanes_ir:
    push    {r4-r11, lr}
    adr     r3, .Lrot_fe_inv
    adr     r4, .Lrot_fo_inv
    .balign 16
.Lsqz_loop:
    ldr     r7, [r1]
    ldr     r8, [r1, #100]
    ldrb    r10, [r3], #1
    ldrb    r11, [r4], #1
    adds    r1, r1, #4
    ror     r7, r7, r10
    ror     r8, r8, r11
    deinterleave18 r7, r8, r5, r6, r9
    str     r5, [r0], #4
    str     r6, [r0], #4
    subs    r2, r2, #1
    bne     .Lsqz_loop
    pop     {r4-r11, pc}
    .size keccak_squeeze_lanes_ir, . - keccak_squeeze_lanes_ir

    .balign 4
.Lrc_ir:
    .word   0x00000001, 0x00000000
    .word   0x00000000, 0x00022400
    .word   0x00000000, 0x00022E00
    .word   0x00000000, 0x02020200
    .word   0x00000001, 0x00022C00
    .word   0x00000001, 0x02000000
    .word   0x00000001, 0x02022200
    .word   0x00000001, 0x00020A00
    .word   0x00000000, 0x00002C00
    .word   0x00000000, 0x00002800
    .word   0x00000001, 0x02020800
    .word   0x00000000, 0x02000C00
    .word   0x00000001, 0x02022C00
    .word   0x00000001, 0x00002E00
    .word   0x00000001, 0x00022A00
    .word   0x00000001, 0x00020600
    .word   0x00000000, 0x00020600
    .word   0x00000000, 0x00002200
    .word   0x00000000, 0x00020C00
    .word   0x00000000, 0x02000E00
    .word   0x00000001, 0x02022200
    .word   0x00000000, 0x00022200
    .word   0x00000001, 0x02000000
    .word   0x00000000, 0x02020A00

.Lrot_fe:
    .byte   0, 20, 0, 0, 0, 14, 10, 24, 23, 9, 1, 23, 22, 4, 9, 4, 18, 15, 18, 28, 19, 5, 10, 11, 11
.Lrot_fo:
    .byte   22, 10, 9, 22, 22, 23, 0, 1, 0, 18, 10, 13, 12, 26, 31, 13, 8, 5, 27, 5, 9, 27, 19, 9, 1
.Lrot_fe_inv:
    .byte   0, 12, 0, 0, 0, 18, 22, 8, 9, 23, 31, 9, 10, 28, 23, 28, 14, 17, 14, 4, 13, 27, 22, 21, 21
.Lrot_fo_inv:
    .byte   10, 22, 23, 10, 10, 9, 0, 31, 0, 14, 22, 19, 20, 6, 1, 19, 24, 27, 5, 27, 23, 5, 13, 23, 31
    .balign 4
