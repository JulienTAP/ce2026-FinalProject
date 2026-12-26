#ifndef POLY_H
#define POLY_H

#include <stdint.h>
#include "params.h"
#include "fips202.h"

typedef struct {
  int32_t coeffs[N];
} poly;

#define poly_reduce DILITHIUM_NAMESPACE(poly_reduce)
void poly_reduce(poly *a);
#define poly_reduce_c DILITHIUM_NAMESPACE(poly_reduce_c)
void poly_reduce_c(poly *a);
#define poly_caddq DILITHIUM_NAMESPACE(poly_caddq)
void poly_caddq(poly *a);

#define poly_add DILITHIUM_NAMESPACE(poly_add)
void poly_add(poly *c, const poly *a, const poly *b);
#define poly_sub DILITHIUM_NAMESPACE(poly_sub)
void poly_sub(poly *c, const poly *a, const poly *b);
#define poly_shiftl DILITHIUM_NAMESPACE(poly_shiftl)
void poly_shiftl(poly *a);

#define poly_ntt DILITHIUM_NAMESPACE(poly_ntt)
void poly_ntt(poly *a);
#define poly_invntt_tomont DILITHIUM_NAMESPACE(poly_invntt_tomont)
void poly_invntt_tomont(poly *a);
#define poly_pointwise_montgomery DILITHIUM_NAMESPACE(poly_pointwise_montgomery)
void poly_pointwise_montgomery(poly *c, const poly *a, const poly *b);
#define poly_pointwise_montgomery_c DILITHIUM_NAMESPACE(poly_pointwise_montgomery_c)
void poly_pointwise_montgomery_c(poly *c, const poly *a, const poly *b);
#define poly_pointwise_acc_montgomery DILITHIUM_NAMESPACE(poly_pointwise_acc_montgomery)
void poly_pointwise_acc_montgomery(poly *c, const poly *a, const poly *b);

#define poly_power2round DILITHIUM_NAMESPACE(poly_power2round)
void poly_power2round(poly *a1, poly *a0, const poly *a);
#define poly_decompose DILITHIUM_NAMESPACE(poly_decompose)
void poly_decompose(poly *a1, poly *a0, const poly *a);
#define poly_make_hint DILITHIUM_NAMESPACE(poly_make_hint)
unsigned int poly_make_hint(poly *h, const poly *a0, const poly *a1);
#define poly_use_hint DILITHIUM_NAMESPACE(poly_use_hint)
void poly_use_hint(poly *b, const poly *a, const poly *h);

#define poly_chknorm DILITHIUM_NAMESPACE(poly_chknorm)
int poly_chknorm(const poly *a, int32_t B);
#define poly_uniform DILITHIUM_NAMESPACE(poly_uniform)
void poly_uniform(poly *a,
                  const uint8_t seed[SEEDBYTES],
                  uint16_t nonce);
#define poly_uniform_eta DILITHIUM_NAMESPACE(poly_uniform_eta)
void poly_uniform_eta(poly *a,
                      const uint8_t seed[CRHBYTES],
                      uint16_t nonce);
#define poly_uniform_gamma1 DILITHIUM_NAMESPACE(poly_uniform_gamma1)
void poly_uniform_gamma1(poly *a,
                         const uint8_t seed[CRHBYTES],
                         uint16_t nonce);
#define poly_challenge DILITHIUM_NAMESPACE(poly_challenge)
void poly_challenge(poly *c, const uint8_t seed[CTILDEBYTES]);

#define polyeta_pack DILITHIUM_NAMESPACE(polyeta_pack)
void polyeta_pack(uint8_t *r, const poly *a);
#define polyeta_unpack DILITHIUM_NAMESPACE(polyeta_unpack)
void polyeta_unpack(poly *r, const uint8_t *a);

#define polyt1_pack DILITHIUM_NAMESPACE(polyt1_pack)
void polyt1_pack(uint8_t *r, const poly *a);
#define polyt1_unpack DILITHIUM_NAMESPACE(polyt1_unpack)
void polyt1_unpack(poly *r, const uint8_t *a);

#define polyt0_pack DILITHIUM_NAMESPACE(polyt0_pack)
void polyt0_pack(uint8_t *r, const poly *a);
#define polyt0_unpack DILITHIUM_NAMESPACE(polyt0_unpack)
void polyt0_unpack(poly *r, const uint8_t *a);

#define polyz_pack DILITHIUM_NAMESPACE(polyz_pack)
void polyz_pack(uint8_t *r, const poly *a);
#define polyz_unpack DILITHIUM_NAMESPACE(polyz_unpack)
void polyz_unpack(poly *r, const uint8_t *a);

#define polyz_unpack_add DILITHIUM_NAMESPACE(polyz_unpack_add)
void polyz_unpack_add(poly *r, const uint8_t *a);

#define polyw1_pack DILITHIUM_NAMESPACE(polyw1_pack)
void polyw1_pack(uint8_t *r, const poly *a);

/* Streaming / low-stack polynomial primitives */
#define poly_uniform_pointwise_acc_montgomery \
        DILITHIUM_NAMESPACE(poly_uniform_pointwise_acc_montgomery)
void poly_uniform_pointwise_acc_montgomery(poly *acc,
                                           const poly *v,
                                           const uint8_t rho[SEEDBYTES],
                                           uint16_t nonce,
                                           keccak_state *st,
                                           uint32_t buf42[SHAKE128_RATE / 4],
                                           int init);

#define poly_uniform_eta_stream DILITHIUM_NAMESPACE(poly_uniform_eta_stream)
void poly_uniform_eta_stream(poly *a,
                             const uint8_t seed[CRHBYTES],
                             uint16_t nonce,
                             keccak_state *st);

#define poly_uniform_gamma1_stream DILITHIUM_NAMESPACE(poly_uniform_gamma1_stream)
void poly_uniform_gamma1_stream(poly *a,
                                const uint8_t seed[CRHBYTES],
                                uint16_t nonce,
                                keccak_state *st);

#define poly_uniform_gamma1_add_stream DILITHIUM_NAMESPACE(poly_uniform_gamma1_add_stream)
void poly_uniform_gamma1_add_stream(poly *a,
                                    const uint8_t seed[CRHBYTES],
                                    uint16_t nonce,
                                    keccak_state *st);

#define poly_challenge_stream DILITHIUM_NAMESPACE(poly_challenge_stream)
void poly_challenge_stream(poly *c,
                           const uint8_t seed[CTILDEBYTES],
                           keccak_state *st);

#define poly_challenge_compact DILITHIUM_NAMESPACE(poly_challenge_compact)
void poly_challenge_compact(uint8_t pos_arr[TAU],
                            uint64_t *neg_mask,
                            const uint8_t seed[CTILDEBYTES],
                            keccak_state *st,
                            poly *scratch);

#define poly_sub_sparse_mul DILITHIUM_NAMESPACE(poly_sub_sparse_mul)
void poly_sub_sparse_mul(poly *acc,
                         const poly *t1_shifted,
                         const uint8_t pos_arr[TAU],
                         uint64_t neg_mask);

#define poly_decompose_pack_w1 DILITHIUM_NAMESPACE(poly_decompose_pack_w1)
void poly_decompose_pack_w1(uint8_t w1_row[POLYW1_PACKEDBYTES], const poly *w);

#if GAMMA2 == (Q-1)/88
#define POLYW0_PACKEDBYTES 576
#elif GAMMA2 == (Q-1)/32
#define POLYW0_PACKEDBYTES 608
#endif

#define poly_decompose_pack_w0_w1 DILITHIUM_NAMESPACE(poly_decompose_pack_w0_w1)
void poly_decompose_pack_w0_w1(uint8_t w0_packed[POLYW0_PACKEDBYTES],
                               uint8_t w1_row[POLYW1_PACKEDBYTES],
                               const poly *w);

#define poly_w0_sub_reduce_chknorm_repack \
        DILITHIUM_NAMESPACE(poly_w0_sub_reduce_chknorm_repack)
int poly_w0_sub_reduce_chknorm_repack(uint8_t w0_packed[POLYW0_PACKEDBYTES],
                                      const poly *cs2,
                                      int32_t bound);

#define poly_make_hint_w0_packed DILITHIUM_NAMESPACE(poly_make_hint_w0_packed)
unsigned int poly_make_hint_w0_packed(uint8_t h_bits_row[N / 8],
                                      const uint8_t w0_packed[POLYW0_PACKEDBYTES],
                                      const uint8_t w1_row[POLYW1_PACKEDBYTES],
                                      const poly *ct0);

#endif
