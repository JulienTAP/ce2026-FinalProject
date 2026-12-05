/* Bit-interleaved Keccak-f[1600] permutation for Arm Cortex-M4 (Armv7-M).
 *
 * Register use:
 *   r0  = source-state pointer (ping-pong base 1)
 *   r1  = destination pointer  (ping-pong base 2)
 *   r2  = round-constant table pointer (advanced +8 per round)
 *   r3..r12 = five [low,high] lane pairs (C values then BC values)
 *   lr  = scratch / loop counter
 * Stack frame (bytes, relative to final sp):
 *   [sp+ 0..199]  200-byte ping-pong buffer (interleaved state)
 *   [sp+200+8x]   DE[x], [sp+204+8x] DO[x] (x = 0..4)
 *   [sp+240]      round counter
 *
 * Ping-pong: the round writes its result to the other buffer, so 24
 * (even) rounds always leave the result in the caller's buffer, which
 * is de-interleaved in place before returning.
 */

    .syntax unified
    .cpu cortex-m4
    .thumb

    .global KeccakF1600_StatePermute
    .type KeccakF1600_StatePermute, %function
    .align 2
KeccakF1600_StatePermute:
    push    {r2-r12, lr}
    sub     sp, #248

    /* ---------------------------------------------------------- */
    /* Convert the 25-lane state in place from canonical (lo, hi) */
    /* words to bit-interleaved (E, O) pairs.                     */
    /*                                                            */
    /* E = even bits of the 64-bit lane compacted to 32 bits,     */
    /* O = odd bits compacted. Compaction: gather bits of each    */
    /* 16-bit half with the classic 4-step mask chain.            */
    /* ---------------------------------------------------------- */
    mov     r1, #25
.Linterleave:
    ldr     r3, [r0], #4            /* lo */
    ldr     r4, [r0], #4            /* hi */
    and     r5, r3, #0x55555555     /* even bits of lo, at even positions */
    and     r6, r4, #0x55555555     /* even bits of hi */
    and     r7, r3, #0xAAAAAAAA     /* odd bits of lo, at odd positions */
    lsr     r7, r7, #1              /* align odd bits to even positions */
    and     r8, r4, #0xAAAAAAAA
    lsr     r8, r8, #1
    orr     r5, r5, r5, lsr #1
    and     r5, r5, #0x33333333
    orr     r6, r6, r6, lsr #1
    and     r6, r6, #0x33333333
    orr     r5, r5, r5, lsr #2
    and     r5, r5, #0x0F0F0F0F
    orr     r6, r6, r6, lsr #2
    and     r6, r6, #0x0F0F0F0F
    orr     r5, r5, r5, lsr #4
    and     r5, r5, #0x00FF00FF
    orr     r6, r6, r6, lsr #4
    and     r6, r6, #0x00FF00FF
    orr     r5, r5, r5, lsr #8   /* low 16 valid, bits 16-23 garbage */
    orr     r6, r6, r6, lsr #8
    orr     r7, r7, r7, lsr #1
    and     r7, r7, #0x33333333
    orr     r8, r8, r8, lsr #1
    and     r8, r8, #0x33333333
    orr     r7, r7, r7, lsr #2
    and     r7, r7, #0x0F0F0F0F
    orr     r8, r8, r8, lsr #2
    and     r8, r8, #0x0F0F0F0F
    orr     r7, r7, r7, lsr #4
    and     r7, r7, #0x00FF00FF
    orr     r8, r8, r8, lsr #4
    and     r8, r8, #0x00FF00FF
    orr     r7, r7, r7, lsr #8   /* low 16 valid, bits 16-23 garbage */
    orr     r8, r8, r8, lsr #8
    bic     r5, r5, #0x00FF0000     /* drop compact(lo) garbage */
    bic     r7, r7, #0x00FF0000
    orr     r3, r5, r6, lsl #16     /* E = compact(lo) | compact(hi)<<16 */
    orr     r4, r7, r8, lsl #16     /* O */
    str     r3, [r0, #-8]
    str     r4, [r0, #-4]
    subs    r1, #1
    bne     .Linterleave

    /* ping-pong setup: r0 = state, r1 = scratch buffer on stack */
    sub     r0, r0, #200             /* rewind r0 to the array base */
    add     r1, sp, #0
    ldr     r2, =.Lround_constants
    mov     lr, #24
    str     lr, [sp, #240]          /* round counter */

.Lround_loop:
    /* ---------------------------------------------------------- */
    /* theta part 1: column parities C[x] = xor of lanes x+5y.    */
    /* Column x is computed into pair x; pair x+1 (column x+1 is  */
    /* not computed yet) serves as the load scratch. Column 4 has */
    /* no free pair and accumulates via lr.                       */
    /* ---------------------------------------------------------- */
    /* C[0]: lanes at byte offsets 0, +40*y */
    ldrd    r3, r4, [r0, #0]
    ldrd    r5, r6, [r0, #40]
    eor     r3, r3, r5
    eor     r4, r4, r6
    ldrd    r5, r6, [r0, #80]
    eor     r3, r3, r5
    eor     r4, r4, r6
    ldrd    r5, r6, [r0, #120]
    eor     r3, r3, r5
    eor     r4, r4, r6
    ldrd    r5, r6, [r0, #160]
    eor     r3, r3, r5
    eor     r4, r4, r6
    /* C[1]: lanes at byte offsets 8, +40*y */
    ldrd    r5, r6, [r0, #8]
    ldrd    r7, r8, [r0, #48]
    eor     r5, r5, r7
    eor     r6, r6, r8
    ldrd    r7, r8, [r0, #88]
    eor     r5, r5, r7
    eor     r6, r6, r8
    ldrd    r7, r8, [r0, #128]
    eor     r5, r5, r7
    eor     r6, r6, r8
    ldrd    r7, r8, [r0, #168]
    eor     r5, r5, r7
    eor     r6, r6, r8
    /* C[2]: lanes at byte offsets 16, +40*y */
    ldrd    r7, r8, [r0, #16]
    ldrd    r9, r10, [r0, #56]
    eor     r7, r7, r9
    eor     r8, r8, r10
    ldrd    r9, r10, [r0, #96]
    eor     r7, r7, r9
    eor     r8, r8, r10
    ldrd    r9, r10, [r0, #136]
    eor     r7, r7, r9
    eor     r8, r8, r10
    ldrd    r9, r10, [r0, #176]
    eor     r7, r7, r9
    eor     r8, r8, r10
    /* C[3]: lanes at byte offsets 24, +40*y */
    ldrd    r9, r10, [r0, #24]
    ldrd    r11, r12, [r0, #64]
    eor     r9, r9, r11
    eor     r10, r10, r12
    ldrd    r11, r12, [r0, #104]
    eor     r9, r9, r11
    eor     r10, r10, r12
    ldrd    r11, r12, [r0, #144]
    eor     r9, r9, r11
    eor     r10, r10, r12
    ldrd    r11, r12, [r0, #184]
    eor     r9, r9, r11
    eor     r10, r10, r12
    /* C[4]: accumulate via lr (no free pair) */
    ldrd    r11, r12, [r0, #32]
    ldr     lr, [r0, #72]
    eor     r11, r11, lr
    ldr     lr, [r0, #76]
    eor     r12, r12, lr
    ldr     lr, [r0, #112]
    eor     r11, r11, lr
    ldr     lr, [r0, #116]
    eor     r12, r12, lr
    ldr     lr, [r0, #152]
    eor     r11, r11, lr
    ldr     lr, [r0, #156]
    eor     r12, r12, lr
    ldr     lr, [r0, #192]
    eor     r11, r11, lr
    ldr     lr, [r0, #196]
    eor     r12, r12, lr




    /* ---------------------------------------------------------- */
    /* theta part 2: D[x] = C[x-1] ^ rol(C[x+1], 1), stored to    */
    /* scratch. rol(O,1) == ror(O,31).                            */
    /* ---------------------------------------------------------- */
    /* DE[0] = CE[4] ^ ror(CO[1], 31) */
    ror     lr, r6, #31
    eor     lr, lr, r11
    str     lr, [sp, #200]
    /* DO[0] = CO[4] ^ CE[1] */
    mov     lr, r12
    eor     lr, lr, r5
    str     lr, [sp, #204]
    /* DE[1] = CE[0] ^ ror(CO[2], 31) */
    ror     lr, r8, #31
    eor     lr, lr, r3
    str     lr, [sp, #208]
    /* DO[1] = CO[0] ^ CE[2] */
    mov     lr, r4
    eor     lr, lr, r7
    str     lr, [sp, #212]
    /* DE[2] = CE[1] ^ ror(CO[3], 31) */
    ror     lr, r10, #31
    eor     lr, lr, r5
    str     lr, [sp, #216]
    /* DO[2] = CO[1] ^ CE[3] */
    mov     lr, r6
    eor     lr, lr, r9
    str     lr, [sp, #220]
    /* DE[3] = CE[2] ^ ror(CO[4], 31) */
    ror     lr, r12, #31
    eor     lr, lr, r7
    str     lr, [sp, #224]
    /* DO[3] = CO[2] ^ CE[4] */
    mov     lr, r8
    eor     lr, lr, r11
    str     lr, [sp, #228]
    /* DE[4] = CE[3] ^ ror(CO[0], 31) */
    ror     lr, r4, #31
    eor     lr, lr, r9
    str     lr, [sp, #232]
    /* DO[4] = CO[3] ^ CE[0] */
    mov     lr, r10
    eor     lr, lr, r3
    str     lr, [sp, #236]

    /* ---------------------------------------------------------- */
    /* rho + pi + chi + iota, five slices of five output lanes.   */
    /* Slice g: load input lane (pi source), xor D of its column, */
    /* rotate by rho, keep as BC[k]; then chi folds pairs into    */
    /* the five outputs of output row g.                          */
    /* ---------------------------------------------------------- */
    /* --- slice 0: outputs are state lanes 0..4 --- */
    /* out lane 0 from lane 0, rho 0, D-column 0 */
    ldrd    r3, r4, [r0, #0]
    ldr     lr, [sp, #200]
    eor     r3, r3, lr
    ldr     lr, [sp, #204]
    eor     r4, r4, lr
    /* out lane 1 from lane 6, rho 44, D-column 1 */
    ldrd    r5, r6, [r0, #48]
    ldr     lr, [sp, #208]
    eor     r5, r5, lr
    ldr     lr, [sp, #212]
    eor     r6, r6, lr
    ror r5, r5, #10    /* E' = rol(E,22) */
    ror r6, r6, #10    /* O' = rol(O,22) */
    /* out lane 2 from lane 12, rho 43, D-column 2 */
    ldrd    r7, r8, [r0, #96]
    ldr     lr, [sp, #216]
    eor     r7, r7, lr
    ldr     lr, [sp, #220]
    eor     r8, r8, lr
    mov lr, r7            /* save E */
    ror r7, r8, #10   /* E' = rol(O,22) */
    ror r8, lr, #11   /* O' = rol(E,21) */
    /* out lane 3 from lane 18, rho 21, D-column 3 */
    ldrd    r9, r10, [r0, #144]
    ldr     lr, [sp, #224]
    eor     r9, r9, lr
    ldr     lr, [sp, #228]
    eor     r10, r10, lr
    mov lr, r9            /* save E */
    ror r9, r10, #21   /* E' = rol(O,11) */
    ror r10, lr, #22   /* O' = rol(E,10) */
    /* out lane 4 from lane 24, rho 14, D-column 4 */
    ldrd    r11, r12, [r0, #192]
    ldr     lr, [sp, #232]
    eor     r11, r11, lr
    ldr     lr, [sp, #236]
    eor     r12, r12, lr
    ror r11, r11, #25    /* E' = rol(E,7) */
    ror r12, r12, #25    /* O' = rol(O,7) */
    bic     lr, r9, r7
    eor     lr, lr, r5
    str     lr, [r1, #8]
    bic     lr, r10, r8
    eor     lr, lr, r6
    str     lr, [r1, #12]
    bic     lr, r11, r9
    eor     lr, lr, r7
    str     lr, [r1, #16]
    bic     lr, r12, r10
    eor     lr, lr, r8
    str     lr, [r1, #20]
    bic     lr, r3, r11
    eor     lr, lr, r9
    str     lr, [r1, #24]
    bic     lr, r4, r12
    eor     lr, lr, r10
    str     lr, [r1, #28]
    bic     lr, r5, r3
    eor     lr, lr, r11
    str     lr, [r1, #32]
    bic     lr, r6, r4
    eor     lr, lr, r12
    str     lr, [r1, #36]
    /* out lane 0 with iota (RC at [r2]); r3/r4 free by now */
    bic     lr, r7, r5
    eor     lr, lr, r3
    ldr     r3, [r2]                /* RC even */
    eor     lr, lr, r3
    str     lr, [r1, #0]
    bic     lr, r8, r6
    eor     lr, lr, r4
    ldr     r3, [r2, #4]            /* RC odd */
    eor     lr, lr, r3
    str     lr, [r1, #4]

    /* --- slice 1: outputs are state lanes 5..9 --- */
    /* out lane 5 from lane 3, rho 28, D-column 3 */
    ldrd    r3, r4, [r0, #24]
    ldr     lr, [sp, #224]
    eor     r3, r3, lr
    ldr     lr, [sp, #228]
    eor     r4, r4, lr
    ror r3, r3, #18    /* E' = rol(E,14) */
    ror r4, r4, #18    /* O' = rol(O,14) */
    /* out lane 6 from lane 9, rho 20, D-column 4 */
    ldrd    r5, r6, [r0, #72]
    ldr     lr, [sp, #232]
    eor     r5, r5, lr
    ldr     lr, [sp, #236]
    eor     r6, r6, lr
    ror r5, r5, #22    /* E' = rol(E,10) */
    ror r6, r6, #22    /* O' = rol(O,10) */
    /* out lane 7 from lane 10, rho 3, D-column 0 */
    ldrd    r7, r8, [r0, #80]
    ldr     lr, [sp, #200]
    eor     r7, r7, lr
    ldr     lr, [sp, #204]
    eor     r8, r8, lr
    mov lr, r7            /* save E */
    ror r7, r8, #30   /* E' = rol(O,2) */
    ror r8, lr, #31   /* O' = rol(E,1) */
    /* out lane 8 from lane 16, rho 45, D-column 1 */
    ldrd    r9, r10, [r0, #128]
    ldr     lr, [sp, #208]
    eor     r9, r9, lr
    ldr     lr, [sp, #212]
    eor     r10, r10, lr
    mov lr, r9            /* save E */
    ror r9, r10, #9   /* E' = rol(O,23) */
    ror r10, lr, #10   /* O' = rol(E,22) */
    /* out lane 9 from lane 22, rho 61, D-column 2 */
    ldrd    r11, r12, [r0, #176]
    ldr     lr, [sp, #216]
    eor     r11, r11, lr
    ldr     lr, [sp, #220]
    eor     r12, r12, lr
    mov lr, r11            /* save E */
    ror r11, r12, #1   /* E' = rol(O,31) */
    ror r12, lr, #2   /* O' = rol(E,30) */
    bic     lr, r7, r5
    eor     lr, lr, r3
    str     lr, [r1, #40]
    bic     lr, r8, r6
    eor     lr, lr, r4
    str     lr, [r1, #44]
    bic     lr, r9, r7
    eor     lr, lr, r5
    str     lr, [r1, #48]
    bic     lr, r10, r8
    eor     lr, lr, r6
    str     lr, [r1, #52]
    bic     lr, r11, r9
    eor     lr, lr, r7
    str     lr, [r1, #56]
    bic     lr, r12, r10
    eor     lr, lr, r8
    str     lr, [r1, #60]
    bic     lr, r3, r11
    eor     lr, lr, r9
    str     lr, [r1, #64]
    bic     lr, r4, r12
    eor     lr, lr, r10
    str     lr, [r1, #68]
    bic     lr, r5, r3
    eor     lr, lr, r11
    str     lr, [r1, #72]
    bic     lr, r6, r4
    eor     lr, lr, r12
    str     lr, [r1, #76]

    /* --- slice 2: outputs are state lanes 10..14 --- */
    /* out lane 10 from lane 1, rho 1, D-column 1 */
    ldrd    r3, r4, [r0, #8]
    ldr     lr, [sp, #208]
    eor     r3, r3, lr
    ldr     lr, [sp, #212]
    eor     r4, r4, lr
    mov lr, r3            /* save E */
    ror r3, r4, #31   /* E' = rol(O,1) */
    mov r4, lr           /* O' = E */
    /* out lane 11 from lane 7, rho 6, D-column 2 */
    ldrd    r5, r6, [r0, #56]
    ldr     lr, [sp, #216]
    eor     r5, r5, lr
    ldr     lr, [sp, #220]
    eor     r6, r6, lr
    ror r5, r5, #29    /* E' = rol(E,3) */
    ror r6, r6, #29    /* O' = rol(O,3) */
    /* out lane 12 from lane 13, rho 25, D-column 3 */
    ldrd    r7, r8, [r0, #104]
    ldr     lr, [sp, #224]
    eor     r7, r7, lr
    ldr     lr, [sp, #228]
    eor     r8, r8, lr
    mov lr, r7            /* save E */
    ror r7, r8, #19   /* E' = rol(O,13) */
    ror r8, lr, #20   /* O' = rol(E,12) */
    /* out lane 13 from lane 19, rho 8, D-column 4 */
    ldrd    r9, r10, [r0, #152]
    ldr     lr, [sp, #232]
    eor     r9, r9, lr
    ldr     lr, [sp, #236]
    eor     r10, r10, lr
    ror r9, r9, #28    /* E' = rol(E,4) */
    ror r10, r10, #28    /* O' = rol(O,4) */
    /* out lane 14 from lane 20, rho 18, D-column 0 */
    ldrd    r11, r12, [r0, #160]
    ldr     lr, [sp, #200]
    eor     r11, r11, lr
    ldr     lr, [sp, #204]
    eor     r12, r12, lr
    ror r11, r11, #23    /* E' = rol(E,9) */
    ror r12, r12, #23    /* O' = rol(O,9) */
    bic     lr, r7, r5
    eor     lr, lr, r3
    str     lr, [r1, #80]
    bic     lr, r8, r6
    eor     lr, lr, r4
    str     lr, [r1, #84]
    bic     lr, r9, r7
    eor     lr, lr, r5
    str     lr, [r1, #88]
    bic     lr, r10, r8
    eor     lr, lr, r6
    str     lr, [r1, #92]
    bic     lr, r11, r9
    eor     lr, lr, r7
    str     lr, [r1, #96]
    bic     lr, r12, r10
    eor     lr, lr, r8
    str     lr, [r1, #100]
    bic     lr, r3, r11
    eor     lr, lr, r9
    str     lr, [r1, #104]
    bic     lr, r4, r12
    eor     lr, lr, r10
    str     lr, [r1, #108]
    bic     lr, r5, r3
    eor     lr, lr, r11
    str     lr, [r1, #112]
    bic     lr, r6, r4
    eor     lr, lr, r12
    str     lr, [r1, #116]

    /* --- slice 3: outputs are state lanes 15..19 --- */
    /* out lane 15 from lane 4, rho 27, D-column 4 */
    ldrd    r3, r4, [r0, #32]
    ldr     lr, [sp, #232]
    eor     r3, r3, lr
    ldr     lr, [sp, #236]
    eor     r4, r4, lr
    mov lr, r3            /* save E */
    ror r3, r4, #18   /* E' = rol(O,14) */
    ror r4, lr, #19   /* O' = rol(E,13) */
    /* out lane 16 from lane 5, rho 36, D-column 0 */
    ldrd    r5, r6, [r0, #40]
    ldr     lr, [sp, #200]
    eor     r5, r5, lr
    ldr     lr, [sp, #204]
    eor     r6, r6, lr
    ror r5, r5, #14    /* E' = rol(E,18) */
    ror r6, r6, #14    /* O' = rol(O,18) */
    /* out lane 17 from lane 11, rho 10, D-column 1 */
    ldrd    r7, r8, [r0, #88]
    ldr     lr, [sp, #208]
    eor     r7, r7, lr
    ldr     lr, [sp, #212]
    eor     r8, r8, lr
    ror r7, r7, #27    /* E' = rol(E,5) */
    ror r8, r8, #27    /* O' = rol(O,5) */
    /* out lane 18 from lane 17, rho 15, D-column 2 */
    ldrd    r9, r10, [r0, #136]
    ldr     lr, [sp, #216]
    eor     r9, r9, lr
    ldr     lr, [sp, #220]
    eor     r10, r10, lr
    mov lr, r9            /* save E */
    ror r9, r10, #24   /* E' = rol(O,8) */
    ror r10, lr, #25   /* O' = rol(E,7) */
    /* out lane 19 from lane 23, rho 56, D-column 3 */
    ldrd    r11, r12, [r0, #184]
    ldr     lr, [sp, #224]
    eor     r11, r11, lr
    ldr     lr, [sp, #228]
    eor     r12, r12, lr
    ror r11, r11, #4    /* E' = rol(E,28) */
    ror r12, r12, #4    /* O' = rol(O,28) */
    bic     lr, r7, r5
    eor     lr, lr, r3
    str     lr, [r1, #120]
    bic     lr, r8, r6
    eor     lr, lr, r4
    str     lr, [r1, #124]
    bic     lr, r9, r7
    eor     lr, lr, r5
    str     lr, [r1, #128]
    bic     lr, r10, r8
    eor     lr, lr, r6
    str     lr, [r1, #132]
    bic     lr, r11, r9
    eor     lr, lr, r7
    str     lr, [r1, #136]
    bic     lr, r12, r10
    eor     lr, lr, r8
    str     lr, [r1, #140]
    bic     lr, r3, r11
    eor     lr, lr, r9
    str     lr, [r1, #144]
    bic     lr, r4, r12
    eor     lr, lr, r10
    str     lr, [r1, #148]
    bic     lr, r5, r3
    eor     lr, lr, r11
    str     lr, [r1, #152]
    bic     lr, r6, r4
    eor     lr, lr, r12
    str     lr, [r1, #156]

    /* --- slice 4: outputs are state lanes 20..24 --- */
    /* out lane 20 from lane 2, rho 62, D-column 2 */
    ldrd    r3, r4, [r0, #16]
    ldr     lr, [sp, #216]
    eor     r3, r3, lr
    ldr     lr, [sp, #220]
    eor     r4, r4, lr
    ror r3, r3, #1    /* E' = rol(E,31) */
    ror r4, r4, #1    /* O' = rol(O,31) */
    /* out lane 21 from lane 8, rho 55, D-column 3 */
    ldrd    r5, r6, [r0, #64]
    ldr     lr, [sp, #224]
    eor     r5, r5, lr
    ldr     lr, [sp, #228]
    eor     r6, r6, lr
    mov lr, r5            /* save E */
    ror r5, r6, #4   /* E' = rol(O,28) */
    ror r6, lr, #5   /* O' = rol(E,27) */
    /* out lane 22 from lane 14, rho 39, D-column 4 */
    ldrd    r7, r8, [r0, #112]
    ldr     lr, [sp, #232]
    eor     r7, r7, lr
    ldr     lr, [sp, #236]
    eor     r8, r8, lr
    mov lr, r7            /* save E */
    ror r7, r8, #12   /* E' = rol(O,20) */
    ror r8, lr, #13   /* O' = rol(E,19) */
    /* out lane 23 from lane 15, rho 41, D-column 0 */
    ldrd    r9, r10, [r0, #120]
    ldr     lr, [sp, #200]
    eor     r9, r9, lr
    ldr     lr, [sp, #204]
    eor     r10, r10, lr
    mov lr, r9            /* save E */
    ror r9, r10, #11   /* E' = rol(O,21) */
    ror r10, lr, #12   /* O' = rol(E,20) */
    /* out lane 24 from lane 21, rho 2, D-column 1 */
    ldrd    r11, r12, [r0, #168]
    ldr     lr, [sp, #208]
    eor     r11, r11, lr
    ldr     lr, [sp, #212]
    eor     r12, r12, lr
    ror r11, r11, #31    /* E' = rol(E,1) */
    ror r12, r12, #31    /* O' = rol(O,1) */
    bic     lr, r7, r5
    eor     lr, lr, r3
    str     lr, [r1, #160]
    bic     lr, r8, r6
    eor     lr, lr, r4
    str     lr, [r1, #164]
    bic     lr, r9, r7
    eor     lr, lr, r5
    str     lr, [r1, #168]
    bic     lr, r10, r8
    eor     lr, lr, r6
    str     lr, [r1, #172]
    bic     lr, r11, r9
    eor     lr, lr, r7
    str     lr, [r1, #176]
    bic     lr, r12, r10
    eor     lr, lr, r8
    str     lr, [r1, #180]
    bic     lr, r3, r11
    eor     lr, lr, r9
    str     lr, [r1, #184]
    bic     lr, r4, r12
    eor     lr, lr, r10
    str     lr, [r1, #188]
    bic     lr, r5, r3
    eor     lr, lr, r11
    str     lr, [r1, #192]
    bic     lr, r6, r4
    eor     lr, lr, r12
    str     lr, [r1, #196]

    /* ---------------------------------------------------------- */
    /* loop bookkeeping: advance RC pointer, ping-pong the        */
    /* base pointers, decrement the round counter.                */
    /* ---------------------------------------------------------- */
    adds    r2, r2, #8              /* next round-constant pair */
    eor     r0, r0, r1
    eor     r1, r1, r0
    eor     r0, r0, r1              /* swap from/to pointer */
    ldr     lr, [sp, #240]
    subs    lr, #1
    str     lr, [sp, #240]
    bne     .Lround_loop

    /* r0 = state again (24 swaps); de-interleave in place.       */
    /* lo = spread(E[0:16]) | spread(O[0:16])<<1,                */
    /* hi = spread(E[16:32]) | spread(O[16:32])<<1; spread puts  */
    /* a 16-bit value on the even bit positions of 32 bits.       */
    mov     r1, #25
.Ldeinterleave:
    ldr     r3, [r0], #4            /* E */
    ldr     r4, [r0], #4            /* O */
    lsl     r5, r3, #16
    lsr     r5, r5, #16             /* E low 16 */
    lsl     r6, r4, #16
    lsr     r6, r6, #16             /* O low 16 */
    lsr     r7, r3, #16             /* E high 16 */
    lsr     r8, r4, #16             /* O high 16 */
    orr     r5, r5, r5, lsl #8
    and     r5, r5, #0x00FF00FF
    orr     r6, r6, r6, lsl #8
    and     r6, r6, #0x00FF00FF
    orr     r5, r5, r5, lsl #4
    and     r5, r5, #0x0F0F0F0F
    orr     r6, r6, r6, lsl #4
    and     r6, r6, #0x0F0F0F0F
    orr     r5, r5, r5, lsl #2
    and     r5, r5, #0x33333333
    orr     r6, r6, r6, lsl #2
    and     r6, r6, #0x33333333
    orr     r5, r5, r5, lsl #1
    and     r5, r5, #0x55555555
    orr     r6, r6, r6, lsl #1
    and     r6, r6, #0x55555555
    orr     r7, r7, r7, lsl #8
    and     r7, r7, #0x00FF00FF
    orr     r8, r8, r8, lsl #8
    and     r8, r8, #0x00FF00FF
    orr     r7, r7, r7, lsl #4
    and     r7, r7, #0x0F0F0F0F
    orr     r8, r8, r8, lsl #4
    and     r8, r8, #0x0F0F0F0F
    orr     r7, r7, r7, lsl #2
    and     r7, r7, #0x33333333
    orr     r8, r8, r8, lsl #2
    and     r8, r8, #0x33333333
    orr     r7, r7, r7, lsl #1
    and     r7, r7, #0x55555555
    orr     r8, r8, r8, lsl #1
    and     r8, r8, #0x55555555
    orr     r5, r5, r6, lsl #1      /* lo: even bits from E, odd from O */
    orr     r6, r7, r8, lsl #1      /* hi */
    str     r5, [r0, #-8]
    str     r6, [r0, #-4]
    subs    r1, #1
    bne     .Ldeinterleave

    add     sp, #248
    pop     {r2-r12, lr}
    bx      lr
    .size KeccakF1600_StatePermute, .-KeccakF1600_StatePermute

    .balign 4
    .ltorg

    /* Iota round constants in interleaved form: (E, O) pairs,
     * E = even bits, O = odd bits of the standard RC[0..23]. */
.Lround_constants:
    .word 0x00000001    /* RC[ 0] even, from 0x0000000000000001 */
    .word 0x00000000    /* RC[ 0] odd */
    .word 0x00000000    /* RC[ 1] even, from 0x0000000000008082 */
    .word 0x00000089    /* RC[ 1] odd */
    .word 0x00000000    /* RC[ 2] even, from 0x800000000000808A */
    .word 0x8000008B    /* RC[ 2] odd */
    .word 0x00000000    /* RC[ 3] even, from 0x8000000080008000 */
    .word 0x80008080    /* RC[ 3] odd */
    .word 0x00000001    /* RC[ 4] even, from 0x000000000000808B */
    .word 0x0000008B    /* RC[ 4] odd */
    .word 0x00000001    /* RC[ 5] even, from 0x0000000080000001 */
    .word 0x00008000    /* RC[ 5] odd */
    .word 0x00000001    /* RC[ 6] even, from 0x8000000080008081 */
    .word 0x80008088    /* RC[ 6] odd */
    .word 0x00000001    /* RC[ 7] even, from 0x8000000000008009 */
    .word 0x80000082    /* RC[ 7] odd */
    .word 0x00000000    /* RC[ 8] even, from 0x000000000000008A */
    .word 0x0000000B    /* RC[ 8] odd */
    .word 0x00000000    /* RC[ 9] even, from 0x0000000000000088 */
    .word 0x0000000A    /* RC[ 9] odd */
    .word 0x00000001    /* RC[10] even, from 0x0000000080008009 */
    .word 0x00008082    /* RC[10] odd */
    .word 0x00000000    /* RC[11] even, from 0x000000008000000A */
    .word 0x00008003    /* RC[11] odd */
    .word 0x00000001    /* RC[12] even, from 0x000000008000808B */
    .word 0x0000808B    /* RC[12] odd */
    .word 0x00000001    /* RC[13] even, from 0x800000000000008B */
    .word 0x8000000B    /* RC[13] odd */
    .word 0x00000001    /* RC[14] even, from 0x8000000000008089 */
    .word 0x8000008A    /* RC[14] odd */
    .word 0x00000001    /* RC[15] even, from 0x8000000000008003 */
    .word 0x80000081    /* RC[15] odd */
    .word 0x00000000    /* RC[16] even, from 0x8000000000008002 */
    .word 0x80000081    /* RC[16] odd */
    .word 0x00000000    /* RC[17] even, from 0x8000000000000080 */
    .word 0x80000008    /* RC[17] odd */
    .word 0x00000000    /* RC[18] even, from 0x000000000000800A */
    .word 0x00000083    /* RC[18] odd */
    .word 0x00000000    /* RC[19] even, from 0x800000008000000A */
    .word 0x80008003    /* RC[19] odd */
    .word 0x00000001    /* RC[20] even, from 0x8000000080008081 */
    .word 0x80008088    /* RC[20] odd */
    .word 0x00000000    /* RC[21] even, from 0x8000000000008080 */
    .word 0x80000088    /* RC[21] odd */
    .word 0x00000001    /* RC[22] even, from 0x0000000080000001 */
    .word 0x00008000    /* RC[22] odd */
    .word 0x00000000    /* RC[23] even, from 0x8000000080008008 */
    .word 0x80008082    /* RC[23] odd */

