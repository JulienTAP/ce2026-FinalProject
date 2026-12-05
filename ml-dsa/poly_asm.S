/* Arm Cortex-M4 (Armv7E-M) polynomial arithmetic in assembly for ML-DSA:
 *   - poly_pointwise_montgomery     (in-place safe: c == a or c == b)
 *   - poly_pointwise_acc_montgomery (in-place accumulation: c[i] += a[i]*b[i]*R^-1)
 *   - poly_reduce                   (in-place Barrett-like reduce32)
 * Bit-exact with C reference implementations; strictly constant-time.
 */
#include "config.h"

    .syntax unified
    .cpu cortex-m4
    .fpu fpv4-sp-d16
    .thumb

/* void poly_pointwise_montgomery(poly *c, const poly *a, const poly *b) */
    .section .text
    .global DILITHIUM_NAMESPACE(poly_pointwise_montgomery)
    .type DILITHIUM_NAMESPACE(poly_pointwise_montgomery), %function
    .align 2
DILITHIUM_NAMESPACE(poly_pointwise_montgomery):
    push    {r4-r11, lr}
    ldr     r3, =58728449       /* QINV = q^(-1) mod 2^32 */
    vmov    s0, r3
    ldr     r3, =-8380417       /* -Q */
    vmov    s1, r1              /* save a_ptr */
    add     r1, r0, #1024       /* c + N*4 */
    vmov    s2, r1
.Lpwm_loop:
    vmov    r1, s1
    ldmia   r1!, {r4-r7}
    vmov    s1, r1
    ldmia   r2!, {r8-r11}
    vmov    r1, s0              /* r1 = QINV */

    smull   r12, lr, r4, r8
    mul     r4, r12, r1
    smlal   r12, lr, r4, r3
    mov     r4, lr

    smull   r12, lr, r5, r9
    mul     r5, r12, r1
    smlal   r12, lr, r5, r3
    mov     r5, lr

    smull   r12, lr, r6, r10
    mul     r6, r12, r1
    smlal   r12, lr, r6, r3
    mov     r6, lr

    smull   r12, lr, r7, r11
    mul     r7, r12, r1
    smlal   r12, lr, r7, r3
    mov     r7, lr

    stmia   r0!, {r4-r7}
    vmov    r1, s2
    cmp     r0, r1
    bne     .Lpwm_loop

    pop     {r4-r11, pc}
    .size DILITHIUM_NAMESPACE(poly_pointwise_montgomery), .-DILITHIUM_NAMESPACE(poly_pointwise_montgomery)

/* void poly_pointwise_acc_montgomery(poly *c, const poly *a, const poly *b) */
    .global DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery)
    .type DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery), %function
    .align 2
DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery):
    push    {r4-r11, lr}
    ldr     r3, =58728449       /* QINV = q^(-1) mod 2^32 */
    ldr     r10, =-8380417      /* -Q */
    mov     r11, #128           /* 128 x 2 coeffs = 256 */
.Lpwma_loop:
    ldrd    r4, r5, [r1], #8
    ldrd    r6, r7, [r2], #8
    ldrd    r8, r9, [r0]

    smull   r12, lr, r4, r6
    mul     r4, r12, r3
    smlal   r12, lr, r4, r10
    add     r8, r8, lr

    smull   r12, lr, r5, r7
    mul     r5, r12, r3
    smlal   r12, lr, r5, r10
    add     r9, r9, lr

    strd    r8, r9, [r0], #8
    subs    r11, r11, #1
    bne     .Lpwma_loop

    pop     {r4-r11, pc}
    .size DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery), .-DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery)

/* void poly_reduce(poly *a) */
    .global DILITHIUM_NAMESPACE(poly_reduce)
    .type DILITHIUM_NAMESPACE(poly_reduce), %function
    .align 2
DILITHIUM_NAMESPACE(poly_reduce):
    push    {r4-r7, lr}
    mov     r1, #0x400000       /* 1 << 22 */
    ldr     r2, =8380417        /* Q */
    mov     r3, #64             /* 64 x 4 coeffs = 256 */
.Lred_loop:
    ldmia   r0, {r4-r7}

    add     r12, r4, r1
    asr     r12, r12, #23
    mls     r4, r12, r2, r4

    add     r12, r5, r1
    asr     r12, r12, #23
    mls     r5, r12, r2, r5

    add     r12, r6, r1
    asr     r12, r12, #23
    mls     r6, r12, r2, r6

    add     r12, r7, r1
    asr     r12, r12, #23
    mls     r7, r12, r2, r7

    stmia   r0!, {r4-r7}
    subs    r3, r3, #1
    bne     .Lred_loop

    pop     {r4-r7, pc}
    .size DILITHIUM_NAMESPACE(poly_reduce), .-DILITHIUM_NAMESPACE(poly_reduce)

    .balign 4
    .ltorg
