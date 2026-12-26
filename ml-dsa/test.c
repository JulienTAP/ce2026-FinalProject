#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>
#include "hal.h"
#include "randombytes.h"
#include "sign.h"
#include "params.h"
#include "ntt.h"
#include "reduce.h"

#include "testvectors.inc"

static int test_keygen_vector(void)
{
    uint8_t pk[CRYPTO_PUBLICKEYBYTES];
    uint8_t sk[CRYPTO_SECRETKEYBYTES];
    int i;

    hal_send_str("\n=== Test 1: Keypair Generation ===\n");

    // Generate keypair with test vector seed
    if(crypto_sign_keypair_internal(pk, sk, tv_keypair_seed) != 0) {
        hal_send_str("Keypair generation failed!\n");
        return -1;
    }

    // Compare public key with expected NIST vector
    for(i = 0; i < CRYPTO_PUBLICKEYBYTES; i++) {
        if(pk[i] != tv_expected_pk[i]) {
            hal_send_str("Public key mismatch!\n");
            return -1;
        }
    }

    // Compare secret key with expected NIST vector
    for(i = 0; i < CRYPTO_SECRETKEYBYTES; i++) {
        if(sk[i] != tv_expected_sk[i]) {
            hal_send_str("Secret key mismatch!\n");
            return -1;
        }
    }

    hal_send_str("✓ Keypair generation test vector PASSED\n");
    return 0;
}

static int test_signature_vector(void)
{
    uint8_t sig[CRYPTO_BYTES];
    uint8_t pre[257]; // Maximum prefix size (0 + ctxlen + ctx)
    size_t siglen;
    size_t ctxlen = sizeof(tv_sign_ctx);
    size_t i;

    hal_send_str("\n=== Test 2: Signature Generation ===\n");

    // Construct prefix as done in crypto_sign_signature: pre = (0, ctxlen, ctx)
    pre[0] = 0;                    // Always 0 for regular signing
    pre[1] = ctxlen;               // Length of context
    for(i = 0; i < ctxlen; i++) {  // Copy context data
        pre[2 + i] = tv_sign_ctx[i];
    }

    // Sign message using internal function with test vector inputs
    if(crypto_sign_signature_internal(sig, &siglen,
                                     tv_sign_message, sizeof(tv_sign_message),
                                     pre, 2 + ctxlen,
                                     tv_sign_rnd, tv_sign_sk) != 0) {
        hal_send_str("Signature generation failed!\n");
        return -1;
    }

    // Compare signature
    for(i = 0; i < CRYPTO_BYTES; i++) {
        if(sig[i] != tv_expected_sig[i]) {
            hal_send_str("Signature mismatch!\n");
            return -1;
        }
    }

    hal_send_str("✓ Signature generation test vector PASSED\n");
    return 0;
}

static int test_valid_signature_verification(void)
{
    uint8_t pre[257]; // Maximum prefix size (0 + ctxlen + ctx)
    size_t ctxlen = sizeof(tv_verify_pos_ctx);
    size_t i;
    int result;

    hal_send_str("\n=== Test 3: Valid Signature Verification ===\n");

    // Construct prefix as done in crypto_sign_verify: pre = (0, ctxlen, ctx)
    pre[0] = 0;                    // Always 0 for regular signing
    pre[1] = ctxlen;               // Length of context
    for(i = 0; i < ctxlen; i++) {  // Copy context data
        pre[2 + i] = tv_verify_pos_ctx[i];
    }

    // Verify signature using internal function with test vector inputs
    result = crypto_sign_verify_internal(tv_verify_pos_sig, CRYPTO_BYTES,
                                        tv_verify_pos_message, sizeof(tv_verify_pos_message),
                                        pre, 2 + ctxlen,
                                        tv_verify_pos_pk);

    if(result != 0) {
        hal_send_str("Valid signature verification failed (unexpected)!\n");
        return -1;
    }

    hal_send_str("✓ Valid signature verification test vector PASSED\n");
    return 0;
}

static int test_invalid_signature_verification(void)
{
    uint8_t pre[257]; // Maximum prefix size (0 + ctxlen + ctx)
    size_t ctxlen = sizeof(tv_verify_neg_ctx);
    size_t i;
    int result;

    hal_send_str("\n=== Test 4: Invalid Signature Verification ===\n");

    // Construct prefix as done in crypto_sign_verify: pre = (0, ctxlen, ctx)
    pre[0] = 0;                    // Always 0 for regular signing
    pre[1] = ctxlen;               // Length of context
    for(i = 0; i < ctxlen; i++) {  // Copy context data
        pre[2 + i] = tv_verify_neg_ctx[i];
    }

    // Verify signature using internal function with test vector inputs
    result = crypto_sign_verify_internal(tv_verify_neg_sig, CRYPTO_BYTES,
                                        tv_verify_neg_message, sizeof(tv_verify_neg_message),
                                        pre, 2 + ctxlen,
                                        tv_verify_neg_pk);

    if(result == 0) {
        hal_send_str("Invalid signature verification passed (unexpected)!\n");
        return -1;
    }

    hal_send_str("✓ Invalid signature verification test vector PASSED (verification failed as expected)\n");
    return 0;
}


static int test_functional(void)
{
    uint8_t pk[CRYPTO_PUBLICKEYBYTES];
    uint8_t sk[CRYPTO_SECRETKEYBYTES];
    uint8_t sig[CRYPTO_BYTES];
    uint8_t message[53];
    uint8_t rnd[RNDBYTES];
    uint8_t ctx[1] = {0}; // Empty context
    size_t siglen;
    int i;

    hal_send_str("\n=== Test 5: Functional Test ===\n");

    // Create deterministic 53-byte zero message
    memset(message, 0, 53);

    // Create deterministic randomness for testing
    for(i = 0; i < RNDBYTES; i++) {
        rnd[i] = i;
    }

    // Generate keypair
    if(crypto_sign_keypair(pk, sk) != 0) {
        hal_send_str("Keypair generation failed!\n");
        return -1;
    }
    hal_send_str("✓ Keypair generation successful\n");

    // Sign message using internal function for deterministic results
    if(crypto_sign_signature_internal(sig, &siglen, message, 53, ctx, 0, rnd, sk) != 0) {
        hal_send_str("Signature generation failed!\n");
        return -1;
    }
    hal_send_str("✓ Signature generation successful\n");

    // Verify signature using internal function
    if(crypto_sign_verify_internal(sig, siglen, message, 53, ctx, 0, pk) != 0) {
        hal_send_str("Signature verification failed!\n");
        return -1;
    }
    hal_send_str("✓ Signature verification successful\n");

    hal_send_str("✓ ML-DSA functional test PASSED\n");
    return 0;
}

static void run_speed(void)
{
    uint8_t pk[CRYPTO_PUBLICKEYBYTES];
    uint8_t sk[CRYPTO_SECRETKEYBYTES];
    uint8_t sig[CRYPTO_BYTES];
    uint8_t message[53];
    uint8_t rnd[RNDBYTES];
    uint8_t ctx[1] = {0};
    size_t siglen;
    uint64_t cycles;
    char cycles_str[64];
    poly p;
    int i;

    hal_send_str("\n=== Benchmarks ===\n");

    // Setup test data
    memset(message, 0, 53);
    for(i = 0; i < RNDBYTES; i++) {
        rnd[i] = i;
    }

    // Initialize polynomial for NTT benchmark
    for(i = 0; i < N; i++) {
        p.coeffs[i] = i % Q;
    }

    // Keypair generation benchmark
    cycles = hal_get_time();
    crypto_sign_keypair(pk, sk);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for keypair generation: ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    // Signature generation benchmark (using generated keypair)
    cycles = hal_get_time();
    crypto_sign_signature_internal(sig, &siglen, message, 53, ctx, 0, rnd, sk);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for signature generation: ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    // Signature verification benchmark (using valid signature from above)
    cycles = hal_get_time();
    crypto_sign_verify_internal(sig, siglen, message, 53, ctx, 0, pk);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for signature verification: ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    // poly_ntt benchmark
    cycles = hal_get_time();
    poly_ntt(&p);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for poly_ntt: ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    hal_send_str("Benchmarks completed!\n");
}

static void run_stack(void)
{
    uint8_t pk[CRYPTO_PUBLICKEYBYTES];
    uint8_t sk[CRYPTO_SECRETKEYBYTES];
    uint8_t sig[CRYPTO_BYTES];
    uint8_t message[53];
    uint8_t rnd[RNDBYTES];
    uint8_t ctx[1] = {0};
    size_t siglen;
    size_t stack_usage;
    char outstr[128];

    hal_send_str("\n=== Stack Usage Measurements ===\n");

    // Setup test data
    randombytes(message, 53);
    randombytes(rnd, RNDBYTES);

    // Measure stack usage for keypair generation
    hal_send_str("Measuring keypair generation stack usage...\n");
    hal_spraystack();
    crypto_sign_keypair(pk, sk);
    stack_usage = hal_checkstack();
    sprintf(outstr, "stack usage for keypair generation: %lu bytes", (unsigned long)stack_usage);
    hal_send_str(outstr);

    // Measure stack usage for signature generation
    hal_send_str("Measuring signature generation stack usage...\n");
    hal_spraystack();
    crypto_sign_signature_internal(sig, &siglen, message, 53, ctx, 0, rnd, sk);
    stack_usage = hal_checkstack();
    sprintf(outstr, "stack usage for signature generation: %lu bytes", (unsigned long)stack_usage);
    hal_send_str(outstr);

    // Measure stack usage for signature verification
    hal_send_str("Measuring signature verification stack usage...\n");
    hal_spraystack();
    crypto_sign_verify_internal(sig, siglen, message, 53, ctx, 0, pk);
    stack_usage = hal_checkstack();
    sprintf(outstr, "stack usage for signature verification: %lu bytes", (unsigned long)stack_usage);
    hal_send_str(outstr);

    hal_send_str("Stack measurements completed!\n");
}

static uint32_t diff_prng_state = 0xCE2026D5u;
static uint32_t diff_prng(void)
{
    diff_prng_state ^= diff_prng_state << 13;
    diff_prng_state ^= diff_prng_state >> 17;
    diff_prng_state ^= diff_prng_state << 5;
    return diff_prng_state;
}

static int32_t diff_rand_range(int32_t bound)
{
    uint32_t r = diff_prng();
    return (int32_t)(r % (uint32_t)(2 * bound - 1)) - (bound - 1);
}

static int test_asm_differential(void)
{
    poly a_ref, a_asm, b_in, c_ref, c_asm;
    char outstr[128];
    int trial, idx;

    hal_send_str("\n=== Test 6: ASM vs C Differential Tests ===\n");

    for(trial = 0; trial < 16; trial++) {
        for(idx = 0; idx < N; idx++) {
            a_ref.coeffs[idx] = a_asm.coeffs[idx] = diff_rand_range(Q);
        }
        ntt_c(a_ref.coeffs);
        ntt(a_asm.coeffs);
        for(idx = 0; idx < N; idx++) {
            if(a_ref.coeffs[idx] != a_asm.coeffs[idx]) {
                sprintf(outstr, "ntt mismatch trial %d idx %d\n", trial, idx);
                hal_send_str(outstr);
                return -1;
            }
        }

        for(idx = 0; idx < N; idx++) {
            a_ref.coeffs[idx] = a_asm.coeffs[idx] = diff_rand_range(Q);
        }
        invntt_tomont_c(a_ref.coeffs);
        invntt_tomont(a_asm.coeffs);
        for(idx = 0; idx < N; idx++) {
            if(a_ref.coeffs[idx] != a_asm.coeffs[idx]) {
                sprintf(outstr, "invntt_tomont mismatch trial %d idx %d\n", trial, idx);
                hal_send_str(outstr);
                return -1;
            }
        }

        for(idx = 0; idx < N; idx++) {
            a_ref.coeffs[idx] = a_asm.coeffs[idx] = diff_rand_range(9 * Q);
            b_in.coeffs[idx] = diff_rand_range(Q);
            c_ref.coeffs[idx] = c_asm.coeffs[idx] = diff_rand_range(4 * Q);
        }
        poly_pointwise_montgomery_c(&c_ref, &a_ref, &b_in);
        poly_pointwise_montgomery(&c_asm, &a_asm, &b_in);
        for(idx = 0; idx < N; idx++) {
            if(c_ref.coeffs[idx] != c_asm.coeffs[idx]) {
                sprintf(outstr, "pointwise mismatch trial %d idx %d\n", trial, idx);
                hal_send_str(outstr);
                return -1;
            }
        }

        /* In-place c == a check */
        poly_pointwise_montgomery(&a_asm, &a_asm, &b_in);
        for(idx = 0; idx < N; idx++) {
            if(c_ref.coeffs[idx] != a_asm.coeffs[idx]) {
                sprintf(outstr, "pointwise inplace mismatch trial %d idx %d\n", trial, idx);
                hal_send_str(outstr);
                return -1;
            }
        }

        /* Accumulate check */
        for(idx = 0; idx < N; idx++) {
            a_ref.coeffs[idx] = diff_rand_range(9 * Q);
            b_in.coeffs[idx] = diff_rand_range(Q);
            c_ref.coeffs[idx] = c_asm.coeffs[idx] = diff_rand_range(4 * Q);
            c_ref.coeffs[idx] += montgomery_reduce((int64_t)a_ref.coeffs[idx] * b_in.coeffs[idx]);
        }
        poly_pointwise_acc_montgomery(&c_asm, &a_ref, &b_in);
        for(idx = 0; idx < N; idx++) {
            if(c_ref.coeffs[idx] != c_asm.coeffs[idx]) {
                sprintf(outstr, "pointwise_acc mismatch trial %d idx %d\n", trial, idx);
                hal_send_str(outstr);
                return -1;
            }
        }

        /* poly_reduce check across full valid range */
        for(idx = 0; idx < N; idx++) {
            int32_t v = diff_rand_range(2100000000);
            a_ref.coeffs[idx] = v;
            a_asm.coeffs[idx] = v;
        }
        poly_reduce_c(&a_ref);
        poly_reduce(&a_asm);
        for(idx = 0; idx < N; idx++) {
            if(a_ref.coeffs[idx] != a_asm.coeffs[idx]) {
                sprintf(outstr, "poly_reduce mismatch trial %d idx %d\n", trial, idx);
                hal_send_str(outstr);
                return -1;
            }
        }
    }

    hal_send_str("✓ All ASM polynomial functions match C reference (16 trials)\n");
    return 0;
}

static void run_asm_speed_compare(void)
{
    poly a, b, c;
    uint64_t cycles;
    char cycles_str[64];
    int idx;

    hal_send_str("\n=== Benchmarks: ASM vs C Reference ===\n");
    for(idx = 0; idx < N; idx++) {
        a.coeffs[idx] = idx % Q;
        b.coeffs[idx] = (idx * 7) % Q;
    }

    cycles = hal_get_time();
    ntt_c(a.coeffs);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for ntt (C ref): ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    cycles = hal_get_time();
    ntt(a.coeffs);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for ntt (ASM): ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    for(idx = 0; idx < N; idx++)
        a.coeffs[idx] = idx % Q;
    cycles = hal_get_time();
    invntt_tomont_c(a.coeffs);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for invntt_tomont (C ref): ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    for(idx = 0; idx < N; idx++)
        a.coeffs[idx] = idx % Q;
    cycles = hal_get_time();
    invntt_tomont(a.coeffs);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for invntt_tomont (ASM): ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    cycles = hal_get_time();
    poly_pointwise_montgomery_c(&c, &a, &b);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for poly_pointwise_montgomery (C ref): ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    cycles = hal_get_time();
    poly_pointwise_montgomery(&c, &a, &b);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for poly_pointwise_montgomery (ASM): ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    cycles = hal_get_time();
    poly_reduce_c(&c);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for poly_reduce (C ref): ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);

    cycles = hal_get_time();
    poly_reduce(&c);
    cycles = hal_get_time() - cycles;
    hal_send_str("cycles for poly_reduce (ASM): ");
#ifdef MPS2_AN386
    (void)cycles;
    sprintf(cycles_str, "[cycle counts not meaningful in qemu emulation]\n");
#else
    sprintf(cycles_str, "%llu\n", cycles);
#endif
    hal_send_str(cycles_str);
}

static void run_deterministic_sign_bench(void)
{
#ifndef MPS2_AN386
    uint8_t pk[CRYPTO_PUBLICKEYBYTES];
    uint8_t sk[CRYPTO_SECRETKEYBYTES];
    uint8_t sig[CRYPTO_BYTES];
    uint8_t seed[SEEDBYTES];
    uint8_t msg[53];
    uint8_t rnd[RNDBYTES];
    uint8_t ctx[1] = {0};
    size_t siglen;
    uint64_t total = 0, t0;
    char out[64];
    int k;

    for(k = 0; k < SEEDBYTES; k++) seed[k] = (uint8_t)(0x42 + k);
    for(k = 0; k < 53; k++) msg[k] = (uint8_t)(k * 3);
    crypto_sign_keypair_internal(pk, sk, seed);

    for(k = 0; k < 10; k++) {
        memset(rnd, (uint8_t)(0x10 + k), RNDBYTES);
        t0 = hal_get_time();
        crypto_sign_signature_internal(sig, &siglen, msg, 53, ctx, 0, rnd, sk);
        total += hal_get_time() - t0;
    }
    hal_send_str("cycles for sign deterministic avg10: ");
    sprintf(out, "%llu\n", total / 10);
    hal_send_str(out);
#endif
}

int main(void)
{
    hal_setup(CLOCK_BENCHMARK);

    // First test: verify keypair generation test vectors
    int test_result = test_keygen_vector();
    if(test_result != 0) {
        hal_send_str("\n*** TEST FAILED ***\n");
        return -1;
    }

    // Second test: verify signature generation test vectors
    test_result = test_signature_vector();
    if(test_result != 0) {
        hal_send_str("\n*** TEST FAILED ***\n");
        return -1;
    }

    // Third test: valid signature verification test vector
    test_result = test_valid_signature_verification();
    if(test_result != 0) {
        hal_send_str("\n*** TEST FAILED ***\n");
        return -1;
    }

    // Fourth test: invalid signature verification test vector
    test_result = test_invalid_signature_verification();
    if(test_result != 0) {
        hal_send_str("\n*** TEST FAILED ***\n");
        return -1;
    }

    // Fifth test: functional signature and verification
    test_result = test_functional();
    if(test_result != 0) {
        hal_send_str("\n*** TEST FAILED ***\n");
        return -1;
    }

    run_speed();
    run_stack();

    if(test_asm_differential() != 0) {
        hal_send_str("\n*** TEST FAILED ***\n");
        return -1;
    }
    run_asm_speed_compare();
    run_deterministic_sign_bench();

    hal_send_str("\n*** ALL GOOD ***\n");
    return 0;
}