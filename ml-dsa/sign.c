#include <stdint.h>
#include <string.h>
#include "params.h"
#include "sign.h"
#include "packing.h"
#include "polyvec.h"
#include "poly.h"
#include "rounding.h"
#include "randombytes.h"
#include "symmetric.h"
#include "fips202.h"

/*************************************************
* Name:        crypto_sign_keypair_internal
*
* Description: Generates public and private key with deterministic seed.
*
* Arguments:   - uint8_t *pk: pointer to output public key (allocated
*                             array of CRYPTO_PUBLICKEYBYTES bytes)
*              - uint8_t *sk: pointer to output private key (allocated
*                             array of CRYPTO_SECRETKEYBYTES bytes)
*              - const uint8_t *seed: pointer to input seed (SEEDBYTES bytes)
*
* Returns 0 (success)
**************************************************/
int crypto_sign_keypair_internal(uint8_t *pk, uint8_t *sk,
                                const uint8_t seed[SEEDBYTES]) {
  struct {
    union {
      poly p0;
      uint8_t seedbuf[2*SEEDBYTES + CRHBYTES];
    } u0;
    poly p1;
    keccak_state st;
    uint32_t buf42[SHAKE128_RATE / 4];
    uint8_t rhoprime[CRHBYTES];
  } ws;
  unsigned int i, j;
  uint8_t *sk_key = sk + SEEDBYTES;
  uint8_t *sk_tr  = sk_key + SEEDBYTES;
  uint8_t *sk_s1  = sk_tr + TRBYTES;
  uint8_t *sk_s2  = sk_s1 + L*POLYETA_PACKEDBYTES;
  uint8_t *sk_t0  = sk_s2 + K*POLYETA_PACKEDBYTES;

  /* Expand seed || K || L into rho, rhoprime, key */
  memcpy(ws.u0.seedbuf, seed, SEEDBYTES);
  ws.u0.seedbuf[SEEDBYTES+0] = K;
  ws.u0.seedbuf[SEEDBYTES+1] = L;
  shake256_absorb_once(&ws.st, ws.u0.seedbuf, SEEDBYTES + 2);
  shake256_squeeze(ws.u0.seedbuf, 2*SEEDBYTES + CRHBYTES, &ws.st);

  memcpy(pk, ws.u0.seedbuf, SEEDBYTES);
  memcpy(sk, ws.u0.seedbuf, SEEDBYTES);
  memcpy(ws.rhoprime, ws.u0.seedbuf + SEEDBYTES, CRHBYTES);
  memcpy(sk_key, ws.u0.seedbuf + SEEDBYTES + CRHBYTES, SEEDBYTES);

  /* Sample s1 and pack directly into sk */
  for(j = 0; j < L; ++j) {
    poly_uniform_eta_stream(&ws.p1, ws.rhoprime, (uint16_t)j, &ws.st);
    polyeta_pack(sk_s1 + j*POLYETA_PACKEDBYTES, &ws.p1);
  }

  /* Matrix-vector multiplication streamed row-by-row */
  for(i = 0; i < K; ++i) {
    for(j = 0; j < L; ++j) {
      polyeta_unpack(&ws.p1, sk_s1 + j*POLYETA_PACKEDBYTES);
      poly_ntt(&ws.p1);
      poly_uniform_pointwise_acc_montgomery(&ws.u0.p0, &ws.p1, pk,
                                            (uint16_t)((i << 8) + j),
                                            &ws.st, ws.buf42, j == 0);
    }
    poly_reduce(&ws.u0.p0);
    poly_invntt_tomont(&ws.u0.p0);

    /* Sample s2[i], pack into sk, add to t[i], and split t1[i] / t0[i] */
    poly_uniform_eta_stream(&ws.p1, ws.rhoprime, (uint16_t)(L + i), &ws.st);
    polyeta_pack(sk_s2 + i*POLYETA_PACKEDBYTES, &ws.p1);

    poly_add(&ws.u0.p0, &ws.u0.p0, &ws.p1);
    poly_caddq(&ws.u0.p0);
    poly_power2round(&ws.p1, &ws.u0.p0, &ws.u0.p0);

    polyt1_pack(pk + SEEDBYTES + i*POLYT1_PACKEDBYTES, &ws.p1);
    polyt0_pack(sk_t0 + i*POLYT0_PACKEDBYTES, &ws.u0.p0);
  }

  /* Compute H(rho, t1) directly into sk */
  shake256_absorb_once(&ws.st, pk, CRYPTO_PUBLICKEYBYTES);
  shake256_squeeze(sk_tr, TRBYTES, &ws.st);

  return 0;
}

/*************************************************
* Name:        crypto_sign_keypair
*
* Description: Generates public and private key.
*
* Arguments:   - uint8_t *pk: pointer to output public key (allocated
*                             array of CRYPTO_PUBLICKEYBYTES bytes)
*              - uint8_t *sk: pointer to output private key (allocated
*                             array of CRYPTO_SECRETKEYBYTES bytes)
*
* Returns 0 (success)
**************************************************/
int crypto_sign_keypair(uint8_t *pk, uint8_t *sk) {
  uint8_t seed[SEEDBYTES];

  /* Get randomness for seed */
  randombytes(seed, SEEDBYTES);

  return crypto_sign_keypair_internal(pk, sk, seed);
}

/*************************************************
* Name:        crypto_sign_signature_internal
*
* Description: Computes signature. Internal API.
*
* Arguments:   - uint8_t *sig:   pointer to output signature (of length CRYPTO_BYTES)
*              - size_t *siglen: pointer to output length of signature
*              - uint8_t *m:     pointer to message to be signed
*              - size_t mlen:    length of message
*              - uint8_t *pre:   pointer to prefix string
*              - size_t prelen:  length of prefix string
*              - uint8_t *rnd:   pointer to random seed
*              - uint8_t *sk:    pointer to bit-packed secret key
*
* Returns 0 (success)
**************************************************/
int crypto_sign_signature_internal(uint8_t *sig,
                                   size_t *siglen,
                                   const uint8_t *m,
                                   size_t mlen,
                                   const uint8_t *pre,
                                   size_t prelen,
                                   const uint8_t rnd[RNDBYTES],
                                   const uint8_t *sk)
{
  struct {
    poly p0;
    poly p1;
    keccak_state st;
    union {
      struct {
        keccak_state state_c;
        uint32_t buf42[SHAKE128_RATE / 4];
      } p1;
      uint8_t w0_packed[POLYZ_PACKEDBYTES];
    } u;
    uint8_t mu[CRHBYTES];
    uint8_t rhoprime[CRHBYTES];
    uint8_t w1_row[POLYW1_PACKEDBYTES];
    uint8_t h_bits[K * (N / 8)];
  } ws;
  unsigned int i, j, k, n;
  uint16_t nonce = 0;
  uint16_t y_nonce;
  const uint8_t *rho   = sk;
  const uint8_t *key   = rho + SEEDBYTES;
  const uint8_t *tr    = key + SEEDBYTES;
  const uint8_t *sk_s1 = tr + TRBYTES;
  const uint8_t *sk_s2 = sk_s1 + L*POLYETA_PACKEDBYTES;
  const uint8_t *sk_t0 = sk_s2 + K*POLYETA_PACKEDBYTES;
  uint8_t *sig_z = sig + CTILDEBYTES;
  uint8_t *sig_h = sig_z + L*POLYZ_PACKEDBYTES;
  unsigned int fail;

  /* Compute mu = CRH(tr, pre, msg) */
  shake256_init(&ws.st);
  shake256_absorb(&ws.st, tr, TRBYTES);
  shake256_absorb(&ws.st, pre, prelen);
  shake256_absorb(&ws.st, m, mlen);
  shake256_finalize(&ws.st);
  shake256_squeeze(ws.mu, CRHBYTES, &ws.st);

  /* Compute rhoprime = CRH(key, rnd, mu) */
  shake256_init(&ws.st);
  shake256_absorb(&ws.st, key, SEEDBYTES);
  shake256_absorb(&ws.st, rnd, RNDBYTES);
  shake256_absorb(&ws.st, ws.mu, CRHBYTES);
  shake256_finalize(&ws.st);
  shake256_squeeze(ws.rhoprime, CRHBYTES, &ws.st);

rej:
  y_nonce = nonce++;

  /* Phase 1: sample y[0..L-1] ONCE (cached packed in sig_z, 0 B extra stack)
   * and stream w = Ay row-by-row to compute challenge c_tilde into sig[0..CTILDEBYTES-1] */
  shake256_init(&ws.u.p1.state_c);
  shake256_absorb(&ws.u.p1.state_c, ws.mu, CRHBYTES);
  for(i = 0; i < K; ++i) {
    for(j = 0; j < L; ++j) {
      if(i == 0) {
        poly_uniform_gamma1_stream(&ws.p1, ws.rhoprime,
                                   (uint16_t)(L*y_nonce + j), &ws.st);
        polyz_pack(sig_z + j*POLYZ_PACKEDBYTES, &ws.p1);
      } else {
        polyz_unpack(&ws.p1, sig_z + j*POLYZ_PACKEDBYTES);
      }
      poly_ntt(&ws.p1);
      poly_uniform_pointwise_acc_montgomery(&ws.p0, &ws.p1, rho,
                                            (uint16_t)((i << 8) + j),
                                            &ws.st, ws.u.p1.buf42, j == 0);
    }
    poly_reduce(&ws.p0);
    poly_invntt_tomont(&ws.p0);
    poly_caddq(&ws.p0);
    poly_decompose_pack_w1(ws.w1_row, &ws.p0);
    shake256_absorb(&ws.u.p1.state_c, ws.w1_row, POLYW1_PACKEDBYTES);
  }
  shake256_finalize(&ws.u.p1.state_c);
  shake256_squeeze(sig, CTILDEBYTES, &ws.u.p1.state_c);

  /* Phase 2: check z = y + c*s1 infinity norm (leaving y cached in sig_z for Phase 3) */
  poly_challenge_stream(&ws.p0, sig, &ws.st);
  poly_ntt(&ws.p0);
  fail = 0;
  for(j = 0; j < L; ++j) {
    polyeta_unpack(&ws.p1, sk_s1 + j*POLYETA_PACKEDBYTES);
    poly_ntt(&ws.p1);
    poly_pointwise_montgomery(&ws.p1, &ws.p0, &ws.p1);
    poly_invntt_tomont(&ws.p1);
    polyz_unpack_add(&ws.p1, sig_z + j*POLYZ_PACKEDBYTES);
    poly_reduce(&ws.p1);
    fail |= (unsigned int)poly_chknorm(&ws.p1, GAMMA1 - BETA);
  }
  if(fail)
    goto rej;

  /* Phase 3: recompute w_i from cached y in sig_z, check w0 - c*s2 and c*t0, build hints */
  memset(ws.h_bits, 0, sizeof(ws.h_bits));
  n = 0;
  for(i = 0; i < K; ++i) {
    for(j = 0; j < L; ++j) {
      polyz_unpack(&ws.p1, sig_z + j*POLYZ_PACKEDBYTES);
      poly_ntt(&ws.p1);
      poly_uniform_pointwise_acc_montgomery(&ws.p0, &ws.p1, rho,
                                            (uint16_t)((i << 8) + j),
                                            &ws.st, ws.u.p1.buf42, j == 0);
    }
    poly_reduce(&ws.p0);
    poly_invntt_tomont(&ws.p0);
    poly_caddq(&ws.p0);
    poly_decompose_pack_w0_w1(ws.u.w0_packed, ws.w1_row, &ws.p0);

    poly_challenge_stream(&ws.p0, sig, &ws.st);
    poly_ntt(&ws.p0);

    polyeta_unpack(&ws.p1, sk_s2 + i*POLYETA_PACKEDBYTES);
    poly_ntt(&ws.p1);
    poly_pointwise_montgomery(&ws.p1, &ws.p0, &ws.p1);
    poly_invntt_tomont(&ws.p1);
    if(poly_w0_sub_reduce_chknorm_repack(ws.u.w0_packed, &ws.p1, GAMMA2 - BETA))
      goto rej;

    polyt0_unpack(&ws.p1, sk_t0 + i*POLYT0_PACKEDBYTES);
    poly_ntt(&ws.p1);
    poly_pointwise_montgomery(&ws.p1, &ws.p0, &ws.p1);
    poly_invntt_tomont(&ws.p1);
    poly_reduce(&ws.p1);
    if(poly_chknorm(&ws.p1, GAMMA2))
      goto rej;

    n += poly_make_hint_w0_packed(&ws.h_bits[i * (N / 8)],
                                  ws.u.w0_packed, ws.w1_row, &ws.p1);
  }
  if(n > OMEGA)
    goto rej;

  /* Phase 4 (accepted signature only): pack final z = y + c*s1 in-place into sig_z */
  poly_challenge_stream(&ws.p0, sig, &ws.st);
  poly_ntt(&ws.p0);
  for(j = 0; j < L; ++j) {
    polyeta_unpack(&ws.p1, sk_s1 + j*POLYETA_PACKEDBYTES);
    poly_ntt(&ws.p1);
    poly_pointwise_montgomery(&ws.p1, &ws.p0, &ws.p1);
    poly_invntt_tomont(&ws.p1);
    polyz_unpack_add(&ws.p1, sig_z + j*POLYZ_PACKEDBYTES);
    poly_reduce(&ws.p1);
    polyz_pack(sig_z + j*POLYZ_PACKEDBYTES, &ws.p1);
  }

  /* Encode accepted public hints h into sig_h */
  for(i = 0; i < OMEGA + K; ++i)
    sig_h[i] = 0;
  k = 0;
  for(i = 0; i < K; ++i) {
    for(j = 0; j < N; ++j) {
      if((ws.h_bits[i * (N / 8) + (j >> 3)] >> (j & 7U)) & 1U)
        sig_h[k++] = (uint8_t)j;
    }
    sig_h[OMEGA + i] = (uint8_t)k;
  }

  *siglen = CRYPTO_BYTES;
  return 0;
}

/*************************************************
* Name:        crypto_sign_signature
*
* Description: Computes signature.
*
* Arguments:   - uint8_t *sig:   pointer to output signature (of length CRYPTO_BYTES)
*              - size_t *siglen: pointer to output length of signature
*              - uint8_t *m:     pointer to message to be signed
*              - size_t mlen:    length of message
*              - uint8_t *ctx:   pointer to contex string
*              - size_t ctxlen:  length of contex string
*              - uint8_t *sk:    pointer to bit-packed secret key
*
* Returns 0 (success) or -1 (context string too long)
**************************************************/
int crypto_sign_signature(uint8_t *sig,
                          size_t *siglen,
                          const uint8_t *m,
                          size_t mlen,
                          const uint8_t *ctx,
                          size_t ctxlen,
                          const uint8_t *sk)
{
  size_t i;
  uint8_t pre[257];
  uint8_t rnd[RNDBYTES];

  if(ctxlen > 255)
    return -1;

  /* Prepare pre = (0, ctxlen, ctx) */
  pre[0] = 0;
  pre[1] = ctxlen;
  for(i = 0; i < ctxlen; i++)
    pre[2 + i] = ctx[i];

#ifdef DILITHIUM_RANDOMIZED_SIGNING
  randombytes(rnd, RNDBYTES);
#else
  for(i=0;i<RNDBYTES;i++)
    rnd[i] = 0;
#endif

  crypto_sign_signature_internal(sig,siglen,m,mlen,pre,2+ctxlen,rnd,sk);
  return 0;
}

/*************************************************
* Name:        crypto_sign
*
* Description: Compute signed message.
*
* Arguments:   - uint8_t *sm: pointer to output signed message (allocated
*                             array with CRYPTO_BYTES + mlen bytes),
*                             can be equal to m
*              - size_t *smlen: pointer to output length of signed
*                               message
*              - const uint8_t *m: pointer to message to be signed
*              - size_t mlen: length of message
*              - const uint8_t *ctx: pointer to context string
*              - size_t ctxlen: length of context string
*              - const uint8_t *sk: pointer to bit-packed secret key
*
* Returns 0 (success) or -1 (context string too long)
**************************************************/
int crypto_sign(uint8_t *sm,
                size_t *smlen,
                const uint8_t *m,
                size_t mlen,
                const uint8_t *ctx,
                size_t ctxlen,
                const uint8_t *sk)
{
  int ret;
  size_t i;

  for(i = 0; i < mlen; ++i)
    sm[CRYPTO_BYTES + mlen - 1 - i] = m[mlen - 1 - i];
  ret = crypto_sign_signature(sm, smlen, sm + CRYPTO_BYTES, mlen, ctx, ctxlen, sk);
  *smlen += mlen;
  return ret;
}

/*************************************************
* Name:        crypto_sign_verify_internal
*
* Description: Verifies signature. Internal API.
*
* Arguments:   - uint8_t *m: pointer to input signature
*              - size_t siglen: length of signature
*              - const uint8_t *m: pointer to message
*              - size_t mlen: length of message
*              - const uint8_t *pre: pointer to prefix string
*              - size_t prelen: length of prefix string
*              - const uint8_t *pk: pointer to bit-packed public key
*
* Returns 0 if signature could be verified correctly and -1 otherwise
**************************************************/
int crypto_sign_verify_internal(const uint8_t *sig,
                                size_t siglen,
                                const uint8_t *m,
                                size_t mlen,
                                const uint8_t *pre,
                                size_t prelen,
                                const uint8_t *pk)
{
  struct {
    poly p0;
    poly p1;
    keccak_state st;
    keccak_state state_c2;
    union {
      uint32_t buf42[SHAKE128_RATE / 4];
      uint8_t mu[CRHBYTES];
      uint8_t w1_row[POLYW1_PACKEDBYTES];
      uint8_t c2[CTILDEBYTES];
    } u;
    uint8_t c_pos[TAU];
    uint64_t c_neg_mask;
  } ws;
  unsigned int i, j, k, h_idx, h_end, hint;
  const uint8_t *sig_z = sig + CTILDEBYTES;
  const uint8_t *sig_h = sig_z + L*POLYZ_PACKEDBYTES;

  if(siglen != CRYPTO_BYTES)
    return -1;

  /* Validate hint structure directly on sig */
  k = 0;
  for(i = 0; i < K; ++i) {
    if(sig_h[OMEGA + i] < k || sig_h[OMEGA + i] > OMEGA)
      return -1;
    for(j = k; j < sig_h[OMEGA + i]; ++j) {
      if(j > k && sig_h[j] <= sig_h[j - 1])
        return -1;
    }
    k = sig_h[OMEGA + i];
  }
  for(j = k; j < OMEGA; ++j) {
    if(sig_h[j])
      return -1;
  }

  /* Check z infinity norm one polynomial at a time */
  for(j = 0; j < L; ++j) {
    polyz_unpack(&ws.p1, sig_z + j*POLYZ_PACKEDBYTES);
    if(poly_chknorm(&ws.p1, GAMMA1 - BETA))
      return -1;
  }

  /* Compute CRH(H(rho, t1), pre, msg) */
  shake256_absorb_once(&ws.st, pk, CRYPTO_PUBLICKEYBYTES);
  shake256_squeeze(ws.u.mu, TRBYTES, &ws.st);
  shake256_init(&ws.st);
  shake256_absorb(&ws.st, ws.u.mu, TRBYTES);
  shake256_absorb(&ws.st, pre, prelen);
  shake256_absorb(&ws.st, m, mlen);
  shake256_finalize(&ws.st);
  shake256_squeeze(ws.u.mu, CRHBYTES, &ws.st);

  /* Compact challenge representation using p0 as scratch */
  poly_challenge_compact(ws.c_pos, &ws.c_neg_mask, sig, &ws.st, &ws.p0);

  /* Compute w1' = UseHint(Az - c * 2^D * t1, h) row-by-row */
  shake256_init(&ws.state_c2);
  shake256_absorb(&ws.state_c2, ws.u.mu, CRHBYTES);
  k = 0;
  for(i = 0; i < K; ++i) {
    for(j = 0; j < L; ++j) {
      polyz_unpack(&ws.p1, sig_z + j*POLYZ_PACKEDBYTES);
      poly_ntt(&ws.p1);
      poly_uniform_pointwise_acc_montgomery(&ws.p0, &ws.p1, pk,
                                            (uint16_t)((i << 8) + j),
                                            &ws.st, ws.u.buf42, j == 0);
    }
    poly_reduce(&ws.p0);
    poly_invntt_tomont(&ws.p0);

    polyt1_unpack(&ws.p1, pk + SEEDBYTES + i*POLYT1_PACKEDBYTES);
    poly_shiftl(&ws.p1);
    poly_sub_sparse_mul(&ws.p0, &ws.p1, ws.c_pos, ws.c_neg_mask);

    poly_reduce(&ws.p0);
    poly_caddq(&ws.p0);

    h_idx = k;
    h_end = sig_h[OMEGA + i];
    for(j = 0; j < N; ++j) {
      if(h_idx < h_end && sig_h[h_idx] == j) {
        hint = 1U;
        h_idx++;
      } else {
        hint = 0U;
      }
      ws.p0.coeffs[j] = use_hint(ws.p0.coeffs[j], hint);
    }
    k = h_end;

    polyw1_pack(ws.u.w1_row, &ws.p0);
    shake256_absorb(&ws.state_c2, ws.u.w1_row, POLYW1_PACKEDBYTES);
  }
  shake256_finalize(&ws.state_c2);
  shake256_squeeze(ws.u.c2, CTILDEBYTES, &ws.state_c2);

  for(i = 0; i < CTILDEBYTES; ++i) {
    if(sig[i] != ws.u.c2[i])
      return -1;
  }

  return 0;
}

/*************************************************
* Name:        crypto_sign_verify
*
* Description: Verifies signature.
*
* Arguments:   - uint8_t *m: pointer to input signature
*              - size_t siglen: length of signature
*              - const uint8_t *m: pointer to message
*              - size_t mlen: length of message
*              - const uint8_t *ctx: pointer to context string
*              - size_t ctxlen: length of context string
*              - const uint8_t *pk: pointer to bit-packed public key
*
* Returns 0 if signature could be verified correctly and -1 otherwise
**************************************************/
int crypto_sign_verify(const uint8_t *sig,
                       size_t siglen,
                       const uint8_t *m,
                       size_t mlen,
                       const uint8_t *ctx,
                       size_t ctxlen,
                       const uint8_t *pk)
{
  size_t i;
  uint8_t pre[257];

  if(ctxlen > 255)
    return -1;

  pre[0] = 0;
  pre[1] = ctxlen;
  for(i = 0; i < ctxlen; i++)
    pre[2 + i] = ctx[i];

  return crypto_sign_verify_internal(sig,siglen,m,mlen,pre,2+ctxlen,pk);
}

/*************************************************
* Name:        crypto_sign_open
*
* Description: Verify signed message.
*
* Arguments:   - uint8_t *m: pointer to output message (allocated
*                            array with smlen bytes), can be equal to sm
*              - size_t *mlen: pointer to output length of message
*              - const uint8_t *sm: pointer to signed message
*              - size_t smlen: length of signed message
*              - const uint8_t *ctx: pointer to context tring
*              - size_t ctxlen: length of context string
*              - const uint8_t *pk: pointer to bit-packed public key
*
* Returns 0 if signed message could be verified correctly and -1 otherwise
**************************************************/
int crypto_sign_open(uint8_t *m,
                     size_t *mlen,
                     const uint8_t *sm,
                     size_t smlen,
                     const uint8_t *ctx,
                     size_t ctxlen,
                     const uint8_t *pk)
{
  size_t i;

  if(smlen < CRYPTO_BYTES)
    goto badsig;

  *mlen = smlen - CRYPTO_BYTES;
  if(crypto_sign_verify(sm, CRYPTO_BYTES, sm + CRYPTO_BYTES, *mlen, ctx, ctxlen, pk))
    goto badsig;
  else {
    /* All good, copy msg, return 0 */
    for(i = 0; i < *mlen; ++i)
      m[i] = sm[CRYPTO_BYTES + i];
    return 0;
  }

badsig:
  /* Signature verification failed */
  *mlen = 0;
  for(i = 0; i < smlen; ++i)
    m[i] = 0;

  return -1;
}
