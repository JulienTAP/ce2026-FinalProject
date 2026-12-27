/* Arm Cortex-M4 (Armv7E-M) polynomial arithmetic & public streaming kernels for ML-DSA:
 *   - poly_pointwise_montgomery     (in-place safe, zero-vmov 4-way burst, constant-time)
 *   - poly_pointwise_acc_montgomery (in-place accumulation, constant-time)
 *   - poly_reduce                   (in-place Barrett-like reduce32, constant-time)
 *   - rej_uniform_{set,acc}_block_{fast,tail}_asm
 *                                   (public matrix A: 3-word -> 4-coeff batch + fused MontMAC)
 *   - poly_sub_sparse_mul_asm       (public verify challenge c: 4-way unrolled negacyclic MAC)
 * All functions are bit-exact with C reference implementations.
 */
#include "params.h"

    .syntax unified
    .cpu cortex-m4
    .fpu fpv4-sp-d16
    .thumb

/* ============================================================================
 * void poly_pointwise_montgomery(poly *c, const poly *a, const poly *b)
 * In-place safe (c == a or c == b); zero FPU spills; strictly constant-time.
 * ============================================================================ */
    .section .text
    .global DILITHIUM_NAMESPACE(poly_pointwise_montgomery)
    .type DILITHIUM_NAMESPACE(poly_pointwise_montgomery), %function
    .balign 4
DILITHIUM_NAMESPACE(poly_pointwise_montgomery):
    push    {r4-r11, lr}
    ldr     r3, =58728449       /* QINV = q^(-1) mod 2^32 */
    ldr     r11, =-8380417      /* -Q */
    mov     lr, #64             /* 64 x 4 coeffs = 256 */
    .balign 4
.Lpwm_loop:
    ldmia   r1!, {r4-r7}
    ldrd    r8, r9, [r2], #8

    smull   r12, r4, r4, r8
    mul     r10, r12, r3
    smlal   r12, r4, r10, r11

    smull   r12, r5, r5, r9
    mul     r10, r12, r3
    smlal   r12, r5, r10, r11

    ldrd    r8, r9, [r2], #8

    smull   r12, r6, r6, r8
    mul     r10, r12, r3
    smlal   r12, r6, r10, r11

    smull   r12, r7, r7, r9
    mul     r10, r12, r3
    smlal   r12, r7, r10, r11

    stmia   r0!, {r4-r7}
    subs    lr, lr, #1
    bne     .Lpwm_loop

    pop     {r4-r11, pc}
    .size DILITHIUM_NAMESPACE(poly_pointwise_montgomery), .-DILITHIUM_NAMESPACE(poly_pointwise_montgomery)

/* ============================================================================
 * void poly_pointwise_acc_montgomery(poly *c, const poly *a, const poly *b)
 * In-place accumulation: c[i] += montgomery_reduce(a[i] * b[i]); constant-time.
 * ============================================================================ */
    .global DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery)
    .type DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery), %function
    .balign 4
DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery):
    push    {r4-r11, lr}
    ldr     r3, =58728449       /* QINV */
    ldr     r10, =-8380417      /* -Q */
    mov     r11, #128           /* 128 x 2 coeffs = 256 */
    .balign 4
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

/* ============================================================================
 * void poly_reduce(poly *a)
 * In-place Barrett-like reduce32; strictly constant-time.
 * ============================================================================ */
    .global DILITHIUM_NAMESPACE(poly_reduce)
    .type DILITHIUM_NAMESPACE(poly_reduce), %function
    .balign 4
DILITHIUM_NAMESPACE(poly_reduce):
    push    {r4-r7, lr}
    mov     r1, #0x400000       /* 1 << 22 */
    ldr     r2, =8380417        /* Q */
    mov     r3, #64             /* 64 x 4 coeffs = 256 */
    .balign 4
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

/* ============================================================================
 * Fused public matrix A rejection sampling + Montgomery MAC (SHAKE128 168 B)
 * Processes 14 groups of 3 words (12 B = 4 x 23-bit candidates) per block.
 *   - *_fast_asm: first 4 blocks (4*56 = 224 < 256 -> zero bound check!)
 *   - *_tail_asm: block 4+ (stops when acc reaches acc + 4*rem)
 * Public matrix A (derived from public rho), so rejection branch is public.
 * ============================================================================ */
.macro REJ_MAC_ONE is_acc, is_tail, done_lbl
    cmp     r7, r8
    bhs     91f
    ldr     r11, [r1], #4
.if \is_acc
    ldr     lr, [r0]
.endif
    smull   r12, r7, r7, r11
    mul     r11, r12, r9
    smlal   r12, r7, r11, r10
.if \is_acc
    add     r7, lr, r7
.endif
    str     r7, [r0], #4
.if \is_tail
    cmp     r0, r3
    beq     \done_lbl
.endif
91:
.endm

.macro REJ_BLOCK_BODY is_acc, is_tail, loop_lbl, done_lbl
\loop_lbl:
    ldmia   r2!, {r4, r5, r6}

    ubfx    r7, r4, #0, #23
    REJ_MAC_ONE \is_acc, \is_tail, \done_lbl

    lsr     r7, r4, #24
    orr     r7, r7, r5, lsl #8
    bfc     r7, #23, #9
    REJ_MAC_ONE \is_acc, \is_tail, \done_lbl

    lsr     r7, r5, #16
    orr     r7, r7, r6, lsl #16
    bfc     r7, #23, #9
    REJ_MAC_ONE \is_acc, \is_tail, \done_lbl

    ubfx    r7, r6, #8, #23
    REJ_MAC_ONE \is_acc, \is_tail, \done_lbl

.if \is_tail
    vmov    r12, s1
    cmp     r2, r12
.else
    cmp     r2, r3
.endif
    bne     \loop_lbl
\done_lbl:
    vmov    r1, s0
    sub     r0, r0, r1
    lsr     r0, r0, #2
    pop     {r4-r11, pc}
.endm

/* unsigned int rej_uniform_set_block_fast_asm(int32_t *acc, const int32_t *v, const uint32_t *buf42) */
    .global rej_uniform_set_block_fast_asm
    .type rej_uniform_set_block_fast_asm, %function
    .balign 4
rej_uniform_set_block_fast_asm:
    push    {r4-r11, lr}
    vmov    s0, r0
    add     r3, r2, #168
    ldr     r8, =8380417
    ldr     r9, =58728449
    rsb     r10, r8, #0
    REJ_BLOCK_BODY 0, 0, .Lrset_f_loop, .Lrset_f_done
    .size rej_uniform_set_block_fast_asm, .-rej_uniform_set_block_fast_asm

/* unsigned int rej_uniform_acc_block_fast_asm(int32_t *acc, const int32_t *v, const uint32_t *buf42) */
    .global rej_uniform_acc_block_fast_asm
    .type rej_uniform_acc_block_fast_asm, %function
    .balign 4
rej_uniform_acc_block_fast_asm:
    push    {r4-r11, lr}
    vmov    s0, r0
    add     r3, r2, #168
    ldr     r8, =8380417
    ldr     r9, =58728449
    rsb     r10, r8, #0
    REJ_BLOCK_BODY 1, 0, .Lracc_f_loop, .Lracc_f_done
    .size rej_uniform_acc_block_fast_asm, .-rej_uniform_acc_block_fast_asm

/* unsigned int rej_uniform_set_block_tail_asm(int32_t *acc, const int32_t *v, const uint32_t *buf42, unsigned int rem) */
    .global rej_uniform_set_block_tail_asm
    .type rej_uniform_set_block_tail_asm, %function
    .balign 4
rej_uniform_set_block_tail_asm:
    cmp     r3, #0
    beq     .Lr_zero
    push    {r4-r11, lr}
    vmov    s0, r0
    add     r3, r0, r3, lsl #2
    add     r12, r2, #168
    vmov    s1, r12
    ldr     r8, =8380417
    ldr     r9, =58728449
    rsb     r10, r8, #0
    REJ_BLOCK_BODY 0, 1, .Lrset_t_loop, .Lrset_t_done
    .size rej_uniform_set_block_tail_asm, .-rej_uniform_set_block_tail_asm

/* unsigned int rej_uniform_acc_block_tail_asm(int32_t *acc, const int32_t *v, const uint32_t *buf42, unsigned int rem) */
    .global rej_uniform_acc_block_tail_asm
    .type rej_uniform_acc_block_tail_asm, %function
    .balign 4
rej_uniform_acc_block_tail_asm:
    cmp     r3, #0
    beq     .Lr_zero
    push    {r4-r11, lr}
    vmov    s0, r0
    add     r3, r0, r3, lsl #2
    add     r12, r2, #168
    vmov    s1, r12
    ldr     r8, =8380417
    ldr     r9, =58728449
    rsb     r10, r8, #0
    REJ_BLOCK_BODY 1, 1, .Lracc_t_loop, .Lracc_t_done
.Lr_zero:
    movs    r0, #0
    bx      lr
    .size rej_uniform_acc_block_tail_asm, .-rej_uniform_acc_block_tail_asm

/* ============================================================================
 * void poly_sub_sparse_mul_asm(int32_t *acc, const int32_t *t1,
 *                              const uint8_t *pos_arr, const uint32_t neg_words[2])
 * Used ONLY in verify on public challenge c (TAU = 49 nonzeros in {-1, +1}).
 * Computes acc -= c * t1 mod (X^256 + 1) using 4-way unrolled vector add/sub.
 * ============================================================================ */
.macro VEC_ADD_SUB op, dst, src, len
    lsrs    r7, \len, #2
    beq     82f
81:
    ldmia   \dst, {r8, r9, r10, r11}
    ldrd    r12, lr, [\src], #8
    \op     r8, r8, r12
    \op     r9, r9, lr
    ldrd    r12, lr, [\src], #8
    \op     r10, r10, r12
    \op     r11, r11, lr
    stmia   \dst!, {r8, r9, r10, r11}
    subs    r7, r7, #1
    bne     81b
82:
    ands    r7, \len, #3
    beq     84f
83:
    ldr     r8, [\dst]
    ldr     r9, [\src], #4
    \op     r8, r8, r9
    str     r8, [\dst], #4
    subs    r7, r7, #1
    bne     83b
84:
.endm

    .global poly_sub_sparse_mul_asm
    .type poly_sub_sparse_mul_asm, %function
    .balign 4
poly_sub_sparse_mul_asm:
    push    {r4-r11, lr}
    vmov    s0, r0              /* acc base */
    vmov    s1, r1              /* t1 base */
    ldrd    r0, r1, [r3]        /* r0 = neg_lo, r1 = neg_hi */
    mov     r3, #TAU
    .balign 4
.Lsm_loop:
    ldrb    r6, [r2], #1        /* r6 = p in [0..255] */
    /* Extract LSB of 64-bit (r1:r0) into C flag and shift right by 1 */
    lsrs    r1, r1, #1
    rrxs    r0, r0              /* C = old bit 0 of r0! */
    vmov    r4, s0              /* acc */
    vmov    r5, s1              /* t1 */
    bcs     .Lsm_neg

    /* c[p] = +1 -> acc[p..255] -= t1[0..255-p], acc[0..p-1] += t1[256-p..255] */
    add     r4, r4, r6, lsl #2  /* dst = acc + 4*p */
    rsb     r12, r6, #256       /* lenA = 256 - p */
    vmov    s2, r0
    vmov    s3, r1
    mov     r0, r12             /* r0 = lenA (scratch) */
    VEC_ADD_SUB sub, r4, r5, r0
    /* Now r5 == t1 + 4*(256-p)! */
    vmov    r4, s0              /* dst = acc */
    VEC_ADD_SUB add, r4, r5, r6
    vmov    r0, s2
    vmov    r1, s3
    subs    r3, r3, #1
    bne     .Lsm_loop
    pop     {r4-r11, pc}

.Lsm_neg:
    /* c[p] = -1 -> acc[p..255] += t1[0..255-p], acc[0..p-1] -= t1[256-p..255] */
    add     r4, r4, r6, lsl #2
    rsb     r12, r6, #256
    vmov    s2, r0
    vmov    s3, r1
    mov     r0, r12
    VEC_ADD_SUB add, r4, r5, r0
    vmov    r4, s0
    VEC_ADD_SUB sub, r4, r5, r6
    vmov    r0, s2
    vmov    r1, s3
    subs    r3, r3, #1
    bne     .Lsm_loop
    pop     {r4-r11, pc}
    .size poly_sub_sparse_mul_asm, .-poly_sub_sparse_mul_asm

    .balign 4
    .ltorg
