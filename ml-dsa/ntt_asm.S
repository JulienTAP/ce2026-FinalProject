/* Arm Cortex-M4 (Armv7E-M) 3-pass merged-layer NTT and InvNTT for ML-DSA.
 * Bit-exact with the C reference (ntt_c / invntt_tomont_c).
 * Uses caller-saved FPU registers s0..s11 to avoid stack spills (36-byte frame).
 */
#include "config.h"

    .syntax unified
    .cpu cortex-m4
    .fpu fpv4-sp-d16
    .thumb

.macro ct_bf rA, rB
    smull   r12, lr, \rB, r1
    mul     \rB, r12, r2
    smlal   r12, lr, \rB, r3
    sub     \rB, \rA, lr
    add     \rA, \rA, lr
.endm

.macro gs_bf rA, rB
    sub     lr, \rA, \rB
    add     \rA, \rA, \rB
    smull   r12, \rB, lr, r1
    mul     lr, r12, r2
    smlal   r12, \rB, lr, r3
.endm

.macro mont_mul rX
    smull   r12, lr, \rX, r1
    mul     \rX, r12, r2
    smlal   r12, lr, \rX, r3
    mov     \rX, lr
.endm

    .section .text
    .global DILITHIUM_NAMESPACE(ntt)
    .type DILITHIUM_NAMESPACE(ntt), %function
    .align 2
DILITHIUM_NAMESPACE(ntt):
    push    {r4-r11, lr}
    vmov    s10, r0             /* save base pointer a */
    ldr     r2, =58728449       /* QINV = q^(-1) mod 2^32 */
    ldr     r3, =-8380417       /* -Q */

    /* Pass 1: layers len = 128, 64, 32 (32 iterations, stride 128B) */
    ldr     r1, =zetas_ntt_asm
    vldmia  r1!, {s0-s6}
    vmov    s8, r1              /* save twiddle table pointer */
    add     r1, r0, #128        /* inner end = a + 32*4 */
    vmov    s9, r1
.Lntt_p1:
    ldr     r4,  [r0, #0]
    ldr     r5,  [r0, #128]
    ldr     r6,  [r0, #256]
    ldr     r7,  [r0, #384]
    ldr     r8,  [r0, #512]
    ldr     r9,  [r0, #640]
    ldr     r10, [r0, #768]
    ldr     r11, [r0, #896]

    vmov    r1, s0
    ct_bf   r4, r8
    ct_bf   r5, r9
    ct_bf   r6, r10
    ct_bf   r7, r11

    vmov    r1, s1
    ct_bf   r4, r6
    ct_bf   r5, r7
    vmov    r1, s2
    ct_bf   r8, r10
    ct_bf   r9, r11

    vmov    r1, s3
    ct_bf   r4, r5
    vmov    r1, s4
    ct_bf   r6, r7
    vmov    r1, s5
    ct_bf   r8, r9
    vmov    r1, s6
    ct_bf   r10, r11

    str     r4,  [r0, #0]
    str     r5,  [r0, #128]
    str     r6,  [r0, #256]
    str     r7,  [r0, #384]
    str     r8,  [r0, #512]
    str     r9,  [r0, #640]
    str     r10, [r0, #768]
    str     r11, [r0, #896]
    add     r0, r0, #4
    vmov    r1, s9
    cmp     r0, r1
    bne     .Lntt_p1

    /* Pass 2: layers len = 16, 8, 4 (8 groups x 4 iterations, stride 16B) */
    vmov    r0, s10
    add     r1, r0, #1024       /* outer end = a + 256*4 */
    vmov    s11, r1
.Lntt_p2_outer:
    vmov    r1, s8
    vldmia  r1!, {s0-s6}
    vmov    s8, r1
    add     r1, r0, #16
    vmov    s9, r1
.Lntt_p2_inner:
    ldr     r4,  [r0, #0]
    ldr     r5,  [r0, #16]
    ldr     r6,  [r0, #32]
    ldr     r7,  [r0, #48]
    ldr     r8,  [r0, #64]
    ldr     r9,  [r0, #80]
    ldr     r10, [r0, #96]
    ldr     r11, [r0, #112]

    vmov    r1, s0
    ct_bf   r4, r8
    ct_bf   r5, r9
    ct_bf   r6, r10
    ct_bf   r7, r11

    vmov    r1, s1
    ct_bf   r4, r6
    ct_bf   r5, r7
    vmov    r1, s2
    ct_bf   r8, r10
    ct_bf   r9, r11

    vmov    r1, s3
    ct_bf   r4, r5
    vmov    r1, s4
    ct_bf   r6, r7
    vmov    r1, s5
    ct_bf   r8, r9
    vmov    r1, s6
    ct_bf   r10, r11

    str     r4,  [r0, #0]
    str     r5,  [r0, #16]
    str     r6,  [r0, #32]
    str     r7,  [r0, #48]
    str     r8,  [r0, #64]
    str     r9,  [r0, #80]
    str     r10, [r0, #96]
    str     r11, [r0, #112]
    add     r0, r0, #4
    vmov    r1, s9
    cmp     r0, r1
    bne     .Lntt_p2_inner
    add     r0, r0, #112
    vmov    r1, s11
    cmp     r0, r1
    bne     .Lntt_p2_outer

    /* Pass 3: layers len = 2, 1 (32 contiguous blocks of 8 coeffs) */
    vmov    r0, s10
.Lntt_p3:
    vmov    r1, s8
    vldmia  r1!, {s0-s5}
    vmov    s8, r1
    ldmia   r0, {r4-r11}

    vmov    r1, s0
    ct_bf   r4, r6
    ct_bf   r5, r7
    vmov    r1, s1
    ct_bf   r4, r5
    vmov    r1, s2
    ct_bf   r6, r7

    vmov    r1, s3
    ct_bf   r8, r10
    ct_bf   r9, r11
    vmov    r1, s4
    ct_bf   r8, r9
    vmov    r1, s5
    ct_bf   r10, r11

    stmia   r0!, {r4-r11}
    vmov    r1, s11
    cmp     r0, r1
    bne     .Lntt_p3

    pop     {r4-r11, pc}
    .size DILITHIUM_NAMESPACE(ntt), .-DILITHIUM_NAMESPACE(ntt)

    .global DILITHIUM_NAMESPACE(invntt_tomont)
    .type DILITHIUM_NAMESPACE(invntt_tomont), %function
    .align 2
DILITHIUM_NAMESPACE(invntt_tomont):
    push    {r4-r11, lr}
    vmov    s10, r0
    add     r1, r0, #1024
    vmov    s11, r1
    ldr     r2, =58728449       /* QINV = q^(-1) mod 2^32 */
    ldr     r3, =-8380417       /* -Q */

    /* Pass 1: layers len = 1, 2, 4 (32 contiguous blocks of 8 coeffs) */
    ldr     r1, =zetas_invntt_asm
    vmov    s8, r1
.Linvntt_p1:
    vmov    r1, s8
    vldmia  r1!, {s0-s6}
    vmov    s8, r1
    ldmia   r0, {r4-r11}

    vmov    r1, s0
    gs_bf   r4, r5
    vmov    r1, s1
    gs_bf   r6, r7
    vmov    r1, s2
    gs_bf   r8, r9
    vmov    r1, s3
    gs_bf   r10, r11

    vmov    r1, s4
    gs_bf   r4, r6
    gs_bf   r5, r7
    vmov    r1, s5
    gs_bf   r8, r10
    gs_bf   r9, r11

    vmov    r1, s6
    gs_bf   r4, r8
    gs_bf   r5, r9
    gs_bf   r6, r10
    gs_bf   r7, r11

    stmia   r0!, {r4-r11}
    vmov    r1, s11
    cmp     r0, r1
    bne     .Linvntt_p1

    /* Pass 2: layers len = 8, 16, 32 (4 groups x 8 iterations, stride 32B) */
    vmov    r0, s10
.Linvntt_p2_outer:
    vmov    r1, s8
    vldmia  r1!, {s0-s6}
    vmov    s8, r1
    add     r1, r0, #32
    vmov    s9, r1
.Linvntt_p2_inner:
    ldr     r4,  [r0, #0]
    ldr     r5,  [r0, #32]
    ldr     r6,  [r0, #64]
    ldr     r7,  [r0, #96]
    ldr     r8,  [r0, #128]
    ldr     r9,  [r0, #160]
    ldr     r10, [r0, #192]
    ldr     r11, [r0, #224]

    vmov    r1, s0
    gs_bf   r4, r5
    vmov    r1, s1
    gs_bf   r6, r7
    vmov    r1, s2
    gs_bf   r8, r9
    vmov    r1, s3
    gs_bf   r10, r11

    vmov    r1, s4
    gs_bf   r4, r6
    gs_bf   r5, r7
    vmov    r1, s5
    gs_bf   r8, r10
    gs_bf   r9, r11

    vmov    r1, s6
    gs_bf   r4, r8
    gs_bf   r5, r9
    gs_bf   r6, r10
    gs_bf   r7, r11

    str     r4,  [r0, #0]
    str     r5,  [r0, #32]
    str     r6,  [r0, #64]
    str     r7,  [r0, #96]
    str     r8,  [r0, #128]
    str     r9,  [r0, #160]
    str     r10, [r0, #192]
    str     r11, [r0, #224]
    add     r0, r0, #4
    vmov    r1, s9
    cmp     r0, r1
    bne     .Linvntt_p2_inner
    add     r0, r0, #224
    vmov    r1, s11
    cmp     r0, r1
    bne     .Linvntt_p2_outer

    /* Pass 3: layers len = 64, 128 + scaling by f = 41978 */
    vmov    r0, s10
    add     r1, r0, #256
    vmov    s9, r1
    vmov    r1, s8
    vldmia  r1!, {s0-s3}
.Linvntt_p3:
    ldrd    r4,  r5,  [r0, #0]
    ldrd    r6,  r7,  [r0, #256]
    ldrd    r8,  r9,  [r0, #512]
    ldrd    r10, r11, [r0, #768]

    vmov    r1, s0
    gs_bf   r4, r6
    gs_bf   r5, r7
    vmov    r1, s1
    gs_bf   r8, r10
    gs_bf   r9, r11

    vmov    r1, s2
    gs_bf   r4, r8
    gs_bf   r5, r9
    gs_bf   r6, r10
    gs_bf   r7, r11

    vmov    r1, s3
    mont_mul r4
    mont_mul r5
    mont_mul r6
    mont_mul r7
    mont_mul r8
    mont_mul r9
    mont_mul r10
    mont_mul r11

    strd    r4,  r5,  [r0, #0]
    strd    r6,  r7,  [r0, #256]
    strd    r8,  r9,  [r0, #512]
    strd    r10, r11, [r0, #768]
    add     r0, r0, #8
    vmov    r1, s9
    cmp     r0, r1
    bne     .Linvntt_p3

    pop     {r4-r11, pc}
    .size DILITHIUM_NAMESPACE(invntt_tomont), .-DILITHIUM_NAMESPACE(invntt_tomont)

    .balign 4
    .ltorg

    .section .rodata
    .align 2
zetas_ntt_asm:
    .word 25847, -2608894, -518909, 237124, -777960, -876248, 466468
    .word 1826347, 2725464, 1024112, 2706023, 95776, 3077325, 3530437
    .word 2353451, -1079900, 3585928, -1661693, -3592148, -2537516, 3915439
    .word -359251, -549488, -1119584, -3861115, -3043716, 3574422, -2867647
    .word -2091905, 2619752, -2108549, 3539968, -300467, 2348700, -539299
    .word 3119733, -2118186, -3859737, -1699267, -1643818, 3505694, -3821735
    .word -2884855, -1399561, -3277672, 3507263, -2140649, -1600420, 3699596
    .word 3111497, 1757237, -19422, 811944, 531354, 954230, 3881043
    .word 2680103, 4010497, 280005, 3900724, -2556880, 2071892, -2797779
    .word -3930395, 2091667, 3407706, -1528703, 2316500, 3817976, -3677745
    .word -3342478, 2244091, -3041255, -2446433, -3562462, -1452451, 266997
    .word 2434439, 3475950, -1235728, 3513181, 2176455, -3520352, -3759364
    .word -1585221, -1197226, -3193378, -1257611, 900702, 1859098, 1939314
    .word 909542, 819034, -4083598, 495491, -1613174, -1000202, -43260
    .word -522500, -3190144, -655327, -3122442, -3157330, 2031748, 3207046
    .word -3632928, -3556995, -525098, 126922, -768622, -3595838, 3412210
    .word 342297, 286988, -983419, -2437823, 4108315, 2147896, 3437287
    .word -3342277, 2715295, 1735879, 203044, -2967645, 2842341, 2691481
    .word -3693493, -2590150, 1265009, -411027, 4055324, 1247620, -2477047
    .word 2486353, 1595974, -671102, -3767016, 1250494, -1228525, 2635921
    .word -3548272, -22981, -2994039, 1869119, -1308169, 1903435, -1050970
    .word -381987, -1333058, 1237275, 1349076, -3318210, -1430225, 1852771
    .word -451100, 1312455, -1430430, 3306115, -1962642, -3343383, -1279661
    .word 1917081, 264944, -2546312, -1374803, 508951, 1500165, 777191
    .word 3097992, 2235880, 3406031, 44288, -542412, -2831860, -1100098
    .word -1671176, -1846953, 904516, -2584293, -3724270, 3958618, 594136
    .word -3776993, -3724342, -2013608, 2432395, -8578, 2454455, -164721
    .word 1653064, 1957272, 3369112, -3249728, 185531, -1207385, 2389356
    .word -3183426, 162844, -210977, 1616392, 3014001, 759969, 810149
    .word 1652634, -1316856, -3694233, -1799107, 189548, -3038916, 3523897
    .word -3553272, 3866901, 269760, 3159746, 2213111, -975884, -1851402
    .word 1717735, 472078, -2409325, -426683, 1723600, -177440, -1803090
    .word 1910376, 1315589, -1667432, -1104333, 1341330, -260646, -3833893
    .word 1285669, -2939036, -2235985, -1584928, -420899, -2286327, -812732
    .word 183443, -976891, -1439742, 1612842, -3545687, -3019102, -554416
    .word 3919660, -3881060, -48306, -1362209, -3628969, 3937738, 1400424
    .word 3839961, -846154, 1976782

zetas_invntt_asm:
    .word -1976782, 846154, -1400424, -3937738, -3839961, 3628969, 2797779
    .word 1362209, 48306, -3919660, 554416, 3881060, 3019102, -2071892
    .word 3545687, -1612842, 976891, -183443, 1439742, 812732, 2556880
    .word 2286327, 420899, 2235985, 2939036, 1584928, -1285669, -3900724
    .word 3833893, 260646, 1104333, 1667432, -1341330, -1315589, -3881043
    .word -1910376, 1803090, -1723600, 426683, 177440, 2409325, -954230
    .word -472078, -1717735, 975884, -2213111, 1851402, -3159746, -531354
    .word -269760, -3866901, -3523897, 3038916, 3553272, -189548, -811944
    .word 1799107, 3694233, -1652634, -810149, 1316856, -759969, -3699596
    .word -3014001, -1616392, -162844, 3183426, 210977, -2389356, 1600420
    .word 1207385, -185531, -3369112, -1957272, 3249728, -1653064, 2140649
    .word 164721, -2454455, -2432395, 2013608, 8578, 3724342, -3507263
    .word 3776993, -594136, 3724270, 2584293, -3958618, -904516, 3821735
    .word 1846953, 1671176, 2831860, 542412, 1100098, -44288, -3505694
    .word -3406031, -2235880, -777191, -1500165, -3097992, -508951, 1643818
    .word 1374803, 2546312, -1917081, 1279661, -264944, 3343383, 1699267
    .word 1962642, -3306115, -1312455, 451100, 1430430, -1852771, 539299
    .word 1430225, 3318210, -1237275, 1333058, -1349076, 381987, -2348700
    .word 1050970, -1903435, -1869119, 2994039, 1308169, 22981, 300467
    .word 3548272, -2635921, -1250494, 3767016, 1228525, 671102, -3539968
    .word -1595974, -2486353, -1247620, -4055324, 2477047, 411027, 2867647
    .word -1265009, 2590150, -2691481, -2842341, 3693493, 2967645, -3574422
    .word -203044, -1735879, 3342277, -3437287, -2715295, -2147896, 3043716
    .word -4108315, 2437823, -286988, -342297, 983419, -3412210, 3861115
    .word 3595838, 768622, 525098, 3556995, -126922, 3632928, -3915439
    .word -3207046, -2031748, 3122442, 655327, 3157330, 3190144, 2537516
    .word 522500, 43260, 1613174, -495491, 1000202, 4083598, 3592148
    .word -819034, -909542, -1859098, -900702, -1939314, 1257611, 1661693
    .word 3193378, 1197226, 3759364, 3520352, 1585221, -2176455, -3530437
    .word -3513181, 1235728, -2434439, -266997, -3475950, 1452451, -3077325
    .word 3562462, 2446433, -2244091, 3342478, 3041255, 3677745, -95776
    .word -3817976, -2316500, -3407706, -2091667, 1528703, 3930395, -2706023
    .word -280005, -4010497, 19422, -1757237, -2680103, -3111497, -466468
    .word 3277672, 1399561, 3859737, 2118186, 2884855, -3119733, 876248
    .word 2108549, -2619752, 1119584, 549488, 2091905, 359251, 777960
    .word -3585928, 1079900, -1024112, -2725464, -2353451, -1826347, -237124
    .word 518909, 2608894, -25847, 41978
