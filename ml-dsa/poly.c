#include <stdint.h>
#include "params.h"
#include "poly.h"
#include "ntt.h"
#include "reduce.h"
#include "rounding.h"
#include "symmetric.h"

#ifdef DBENCH
#include "test/cpucycles.h"
extern const uint64_t timing_overhead;
extern uint64_t *tred, *tadd, *tmul, *tround, *tsample, *tpack;
#define DBENCH_START() uint64_t time = cpucycles()
#define DBENCH_STOP(t) t += cpucycles() - time - timing_overhead
#else
#define DBENCH_START()
#define DBENCH_STOP(t)
#endif

/*************************************************
* Name:        poly_reduce_c
*
* Description: Inplace reduction of all coefficients of polynomial to
*              representative in [-6283008,6283008].
*
* Arguments:   - poly *a: pointer to input/output polynomial
**************************************************/
void poly_reduce_c(poly *a) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    a->coeffs[i] = reduce32(a->coeffs[i]);

  DBENCH_STOP(*tred);
}

/*************************************************
* Name:        poly_caddq
*
* Description: For all coefficients of in/out polynomial add Q if
*              coefficient is negative.
*
* Arguments:   - poly *a: pointer to input/output polynomial
**************************************************/
void poly_caddq(poly *a) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    a->coeffs[i] = caddq(a->coeffs[i]);

  DBENCH_STOP(*tred);
}

/*************************************************
* Name:        poly_add
*
* Description: Add polynomials. No modular reduction is performed.
*
* Arguments:   - poly *c: pointer to output polynomial
*              - const poly *a: pointer to first summand
*              - const poly *b: pointer to second summand
**************************************************/
void poly_add(poly *c, const poly *a, const poly *b)  {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    c->coeffs[i] = a->coeffs[i] + b->coeffs[i];

  DBENCH_STOP(*tadd);
}

/*************************************************
* Name:        poly_sub
*
* Description: Subtract polynomials. No modular reduction is
*              performed.
*
* Arguments:   - poly *c: pointer to output polynomial
*              - const poly *a: pointer to first input polynomial
*              - const poly *b: pointer to second input polynomial to be
*                               subtraced from first input polynomial
**************************************************/
void poly_sub(poly *c, const poly *a, const poly *b) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    c->coeffs[i] = a->coeffs[i] - b->coeffs[i];

  DBENCH_STOP(*tadd);
}

/*************************************************
* Name:        poly_shiftl
*
* Description: Multiply polynomial by 2^D without modular reduction. Assumes
*              input coefficients to be less than 2^{31-D} in absolute value.
*
* Arguments:   - poly *a: pointer to input/output polynomial
**************************************************/
void poly_shiftl(poly *a) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    a->coeffs[i] <<= D;

  DBENCH_STOP(*tmul);
}

/*************************************************
* Name:        poly_ntt
*
* Description: Inplace forward NTT. Coefficients can grow by
*              8*Q in absolute value.
*
* Arguments:   - poly *a: pointer to input/output polynomial
**************************************************/
void poly_ntt(poly *a) {
  DBENCH_START();

  ntt(a->coeffs);

  DBENCH_STOP(*tmul);
}

/*************************************************
* Name:        poly_invntt_tomont
*
* Description: Inplace inverse NTT and multiplication by 2^{32}.
*              Input coefficients need to be less than Q in absolute
*              value and output coefficients are again bounded by Q.
*
* Arguments:   - poly *a: pointer to input/output polynomial
**************************************************/
void poly_invntt_tomont(poly *a) {
  DBENCH_START();

  invntt_tomont(a->coeffs);

  DBENCH_STOP(*tmul);
}

/*************************************************
* Name:        poly_pointwise_montgomery_c
*
* Description: Pointwise multiplication of polynomials in NTT domain
*              representation and multiplication of resulting polynomial
*              by 2^{-32}.
*
* Arguments:   - poly *c: pointer to output polynomial
*              - const poly *a: pointer to first input polynomial
*              - const poly *b: pointer to second input polynomial
**************************************************/
void poly_pointwise_montgomery_c(poly *c, const poly *a, const poly *b) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    c->coeffs[i] = montgomery_reduce((int64_t)a->coeffs[i] * b->coeffs[i]);

  DBENCH_STOP(*tmul);
}

/*************************************************
* Name:        poly_power2round
*
* Description: For all coefficients c of the input polynomial,
*              compute c0, c1 such that c mod Q = c1*2^D + c0
*              with -2^{D-1} < c0 <= 2^{D-1}. Assumes coefficients to be
*              standard representatives.
*
* Arguments:   - poly *a1: pointer to output polynomial with coefficients c1
*              - poly *a0: pointer to output polynomial with coefficients c0
*              - const poly *a: pointer to input polynomial
**************************************************/
void poly_power2round(poly *a1, poly *a0, const poly *a) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    a1->coeffs[i] = power2round(&a0->coeffs[i], a->coeffs[i]);

  DBENCH_STOP(*tround);
}

/*************************************************
* Name:        poly_decompose
*
* Description: For all coefficients c of the input polynomial,
*              compute high and low bits c0, c1 such c mod Q = c1*ALPHA + c0
*              with -ALPHA/2 < c0 <= ALPHA/2 except c1 = (Q-1)/ALPHA where we
*              set c1 = 0 and -ALPHA/2 <= c0 = c mod Q - Q < 0.
*              Assumes coefficients to be standard representatives.
*
* Arguments:   - poly *a1: pointer to output polynomial with coefficients c1
*              - poly *a0: pointer to output polynomial with coefficients c0
*              - const poly *a: pointer to input polynomial
**************************************************/
void poly_decompose(poly *a1, poly *a0, const poly *a) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    a1->coeffs[i] = decompose(&a0->coeffs[i], a->coeffs[i]);

  DBENCH_STOP(*tround);
}

/*************************************************
* Name:        poly_make_hint
*
* Description: Compute hint polynomial. The coefficients of which indicate
*              whether the low bits of the corresponding coefficient of
*              the input polynomial overflow into the high bits.
*
* Arguments:   - poly *h: pointer to output hint polynomial
*              - const poly *a0: pointer to low part of input polynomial
*              - const poly *a1: pointer to high part of input polynomial
*
* Returns number of 1 bits.
**************************************************/
unsigned int poly_make_hint(poly *h, const poly *a0, const poly *a1) {
  unsigned int i, s = 0;
  DBENCH_START();

  for(i = 0; i < N; ++i) {
    h->coeffs[i] = make_hint(a0->coeffs[i], a1->coeffs[i]);
    s += h->coeffs[i];
  }

  DBENCH_STOP(*tround);
  return s;
}

/*************************************************
* Name:        poly_use_hint
*
* Description: Use hint polynomial to correct the high bits of a polynomial.
*
* Arguments:   - poly *b: pointer to output polynomial with corrected high bits
*              - const poly *a: pointer to input polynomial
*              - const poly *h: pointer to input hint polynomial
**************************************************/
void poly_use_hint(poly *b, const poly *a, const poly *h) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N; ++i)
    b->coeffs[i] = use_hint(a->coeffs[i], h->coeffs[i]);

  DBENCH_STOP(*tround);
}

/*************************************************
* Name:        poly_chknorm
*
* Description: Check infinity norm of polynomial against given bound.
*              Assumes input coefficients were reduced by reduce32().
*
* Arguments:   - const poly *a: pointer to polynomial
*              - int32_t B: norm bound
*
* Returns 0 if norm is strictly smaller than B <= (Q-1)/8 and 1 otherwise.
**************************************************/
int poly_chknorm(const poly *a, int32_t B) {
  unsigned int i;
  int32_t t;
  uint32_t fail = 0;
  DBENCH_START();

  if(B > (Q-1)/8)
    return 1;

  /* Constant-time norm check across all coefficients without early return. */
  for(i = 0; i < N; ++i) {
    /* Absolute value */
    t = a->coeffs[i] >> 31;
    t = a->coeffs[i] - (t & 2*a->coeffs[i]);
    fail |= (uint32_t)(B - 1 - t) >> 31;
  }

  DBENCH_STOP(*tsample);
  return (int)fail;
}

/*************************************************
* Name:        rej_uniform
*
* Description: Sample uniformly random coefficients in [0, Q-1] by
*              performing rejection sampling on array of random bytes.
*
* Arguments:   - int32_t *a: pointer to output array (allocated)
*              - unsigned int len: number of coefficients to be sampled
*              - const uint8_t *buf: array of random bytes
*              - unsigned int buflen: length of array of random bytes
*
* Returns number of sampled coefficients. Can be smaller than len if not enough
* random bytes were given.
**************************************************/
static unsigned int rej_uniform(int32_t *a,
                                unsigned int len,
                                const uint8_t *buf,
                                unsigned int buflen)
{
  unsigned int ctr, pos;
  uint32_t t;
  DBENCH_START();

  ctr = pos = 0;
  while(ctr < len && pos + 3 <= buflen) {
    t  = buf[pos++];
    t |= (uint32_t)buf[pos++] << 8;
    t |= (uint32_t)buf[pos++] << 16;
    t &= 0x7FFFFF;

    if(t < Q)
      a[ctr++] = t;
  }

  DBENCH_STOP(*tsample);
  return ctr;
}

/*************************************************
* Name:        poly_uniform
*
* Description: Sample polynomial with uniformly random coefficients
*              in [0,Q-1] by performing rejection sampling on the
*              output stream of SHAKE128(seed|nonce)
*
* Arguments:   - poly *a: pointer to output polynomial
*              - const uint8_t seed[]: byte array with seed of length SEEDBYTES
*              - uint16_t nonce: 2-byte nonce
**************************************************/
void poly_uniform(poly *a,
                  const uint8_t seed[SEEDBYTES],
                  uint16_t nonce)
{
  unsigned int ctr = 0;
  stream128_state state;
  uint8_t buf[SHAKE128_RATE];

  stream128_init(&state, seed, nonce);
  while(ctr < N) {
    KeccakF1600_StatePermute_ir(state.s);
    keccak_squeeze_lanes_ir(buf, state.s, SHAKE128_RATE / 8);
    ctr += rej_uniform(a->coeffs + ctr, N - ctr, buf, SHAKE128_RATE);
  }
}

/*************************************************
* Name:        rej_eta
*
* Description: Sample uniformly random coefficients in [-ETA, ETA] by
*              performing rejection sampling on array of random bytes.
*
* Arguments:   - int32_t *a: pointer to output array (allocated)
*              - unsigned int len: number of coefficients to be sampled
*              - const uint8_t *buf: array of random bytes
*              - unsigned int buflen: length of array of random bytes
*
* Returns number of sampled coefficients. Can be smaller than len if not enough
* random bytes were given.
**************************************************/
static unsigned int rej_eta(int32_t *a,
                            unsigned int len,
                            const uint8_t *buf,
                            unsigned int buflen)
{
  unsigned int ctr, pos;
  uint32_t t0, t1;
  DBENCH_START();

  ctr = pos = 0;
  while(ctr < len && pos < buflen) {
    t0 = buf[pos] & 0x0F;
    t1 = buf[pos++] >> 4;

#if ETA == 2
    if(t0 < 15) {
      t0 = t0 - (205*t0 >> 10)*5;
      a[ctr++] = 2 - t0;
    }
    if(t1 < 15 && ctr < len) {
      t1 = t1 - (205*t1 >> 10)*5;
      a[ctr++] = 2 - t1;
    }
#elif ETA == 4
    if(t0 < 9)
      a[ctr++] = 4 - t0;
    if(t1 < 9 && ctr < len)
      a[ctr++] = 4 - t1;
#endif
  }

  DBENCH_STOP(*tsample);
  return ctr;
}

/*************************************************
* Name:        poly_uniform_eta
*
* Description: Sample polynomial with uniformly random coefficients
*              in [-ETA,ETA] by performing rejection sampling on the
*              output stream from SHAKE256(seed|nonce)
*
* Arguments:   - poly *a: pointer to output polynomial
*              - const uint8_t seed[]: byte array with seed of length CRHBYTES
*              - uint16_t nonce: 2-byte nonce
**************************************************/
void poly_uniform_eta(poly *a,
                      const uint8_t seed[CRHBYTES],
                      uint16_t nonce)
{
  stream256_state state;

  poly_uniform_eta_stream(a, seed, nonce, &state);
}

/*************************************************
* Name:        poly_uniform_gamma1
*
* Description: Sample polynomial with uniformly random coefficients
*              in [-(GAMMA1 - 1), GAMMA1] by unpacking output stream
*              of SHAKE256(seed|nonce)
*
* Arguments:   - poly *a: pointer to output polynomial
*              - const uint8_t seed[]: byte array with seed of length CRHBYTES
*              - uint16_t nonce: 16-bit nonce
**************************************************/
void poly_uniform_gamma1(poly *a,
                         const uint8_t seed[CRHBYTES],
                         uint16_t nonce)
{
  stream256_state state;

  poly_uniform_gamma1_stream(a, seed, nonce, &state);
}

/*************************************************
* Name:        poly_challenge
*
* Description: Implementation of H. Samples polynomial with TAU nonzero
*              coefficients in {-1,1} using the output stream of
*              SHAKE256(seed).
*
* Arguments:   - poly *c: pointer to output polynomial
*              - const uint8_t seed[]: byte array containing seed of length CTILDEBYTES
**************************************************/
void poly_challenge(poly *c, const uint8_t seed[CTILDEBYTES]) {
  keccak_state state;

  poly_challenge_stream(c, seed, &state);
}

/*************************************************
* Name:        polyeta_pack
*
* Description: Bit-pack polynomial with coefficients in [-ETA,ETA].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYETA_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void polyeta_pack(uint8_t *r, const poly *a) {
  unsigned int i;
  uint8_t t[8];
  DBENCH_START();

#if ETA == 2
  for(i = 0; i < N/8; ++i) {
    t[0] = ETA - a->coeffs[8*i+0];
    t[1] = ETA - a->coeffs[8*i+1];
    t[2] = ETA - a->coeffs[8*i+2];
    t[3] = ETA - a->coeffs[8*i+3];
    t[4] = ETA - a->coeffs[8*i+4];
    t[5] = ETA - a->coeffs[8*i+5];
    t[6] = ETA - a->coeffs[8*i+6];
    t[7] = ETA - a->coeffs[8*i+7];

    r[3*i+0]  = (t[0] >> 0) | (t[1] << 3) | (t[2] << 6);
    r[3*i+1]  = (t[2] >> 2) | (t[3] << 1) | (t[4] << 4) | (t[5] << 7);
    r[3*i+2]  = (t[5] >> 1) | (t[6] << 2) | (t[7] << 5);
  }
#elif ETA == 4
  for(i = 0; i < N/2; ++i) {
    t[0] = ETA - a->coeffs[2*i+0];
    t[1] = ETA - a->coeffs[2*i+1];
    r[i] = t[0] | (t[1] << 4);
  }
#endif

  DBENCH_STOP(*tpack);
}

/*************************************************
* Name:        polyeta_unpack
*
* Description: Unpack polynomial with coefficients in [-ETA,ETA].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void polyeta_unpack(poly *r, const uint8_t *a) {
  unsigned int i;
  DBENCH_START();

#if ETA == 2
  for(i = 0; i < N/8; ++i) {
    r->coeffs[8*i+0] =  (a[3*i+0] >> 0) & 7;
    r->coeffs[8*i+1] =  (a[3*i+0] >> 3) & 7;
    r->coeffs[8*i+2] = ((a[3*i+0] >> 6) | (a[3*i+1] << 2)) & 7;
    r->coeffs[8*i+3] =  (a[3*i+1] >> 1) & 7;
    r->coeffs[8*i+4] =  (a[3*i+1] >> 4) & 7;
    r->coeffs[8*i+5] = ((a[3*i+1] >> 7) | (a[3*i+2] << 1)) & 7;
    r->coeffs[8*i+6] =  (a[3*i+2] >> 2) & 7;
    r->coeffs[8*i+7] =  (a[3*i+2] >> 5) & 7;

    r->coeffs[8*i+0] = ETA - r->coeffs[8*i+0];
    r->coeffs[8*i+1] = ETA - r->coeffs[8*i+1];
    r->coeffs[8*i+2] = ETA - r->coeffs[8*i+2];
    r->coeffs[8*i+3] = ETA - r->coeffs[8*i+3];
    r->coeffs[8*i+4] = ETA - r->coeffs[8*i+4];
    r->coeffs[8*i+5] = ETA - r->coeffs[8*i+5];
    r->coeffs[8*i+6] = ETA - r->coeffs[8*i+6];
    r->coeffs[8*i+7] = ETA - r->coeffs[8*i+7];
  }
#elif ETA == 4
  for(i = 0; i < N/2; ++i) {
    r->coeffs[2*i+0] = a[i] & 0x0F;
    r->coeffs[2*i+1] = a[i] >> 4;
    r->coeffs[2*i+0] = ETA - r->coeffs[2*i+0];
    r->coeffs[2*i+1] = ETA - r->coeffs[2*i+1];
  }
#endif

  DBENCH_STOP(*tpack);
}

/*************************************************
* Name:        polyt1_pack
*
* Description: Bit-pack polynomial t1 with coefficients fitting in 10 bits.
*              Input coefficients are assumed to be standard representatives.
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYT1_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void polyt1_pack(uint8_t *r, const poly *a) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N/4; ++i) {
    r[5*i+0] = (a->coeffs[4*i+0] >> 0);
    r[5*i+1] = (a->coeffs[4*i+0] >> 8) | (a->coeffs[4*i+1] << 2);
    r[5*i+2] = (a->coeffs[4*i+1] >> 6) | (a->coeffs[4*i+2] << 4);
    r[5*i+3] = (a->coeffs[4*i+2] >> 4) | (a->coeffs[4*i+3] << 6);
    r[5*i+4] = (a->coeffs[4*i+3] >> 2);
  }

  DBENCH_STOP(*tpack);
}

/*************************************************
* Name:        polyt1_unpack
*
* Description: Unpack polynomial t1 with 10-bit coefficients.
*              Output coefficients are standard representatives.
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void polyt1_unpack(poly *r, const uint8_t *a) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N/4; ++i) {
    r->coeffs[4*i+0] = ((a[5*i+0] >> 0) | ((uint32_t)a[5*i+1] << 8)) & 0x3FF;
    r->coeffs[4*i+1] = ((a[5*i+1] >> 2) | ((uint32_t)a[5*i+2] << 6)) & 0x3FF;
    r->coeffs[4*i+2] = ((a[5*i+2] >> 4) | ((uint32_t)a[5*i+3] << 4)) & 0x3FF;
    r->coeffs[4*i+3] = ((a[5*i+3] >> 6) | ((uint32_t)a[5*i+4] << 2)) & 0x3FF;
  }

  DBENCH_STOP(*tpack);
}

/*************************************************
* Name:        polyt0_pack
*
* Description: Bit-pack polynomial t0 with coefficients in ]-2^{D-1}, 2^{D-1}].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYT0_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void polyt0_pack(uint8_t *r, const poly *a) {
  unsigned int i;
  uint32_t t[8];
  DBENCH_START();

  for(i = 0; i < N/8; ++i) {
    t[0] = (1 << (D-1)) - a->coeffs[8*i+0];
    t[1] = (1 << (D-1)) - a->coeffs[8*i+1];
    t[2] = (1 << (D-1)) - a->coeffs[8*i+2];
    t[3] = (1 << (D-1)) - a->coeffs[8*i+3];
    t[4] = (1 << (D-1)) - a->coeffs[8*i+4];
    t[5] = (1 << (D-1)) - a->coeffs[8*i+5];
    t[6] = (1 << (D-1)) - a->coeffs[8*i+6];
    t[7] = (1 << (D-1)) - a->coeffs[8*i+7];

    r[13*i+ 0]  =  t[0];
    r[13*i+ 1]  =  t[0] >>  8;
    r[13*i+ 1] |=  t[1] <<  5;
    r[13*i+ 2]  =  t[1] >>  3;
    r[13*i+ 3]  =  t[1] >> 11;
    r[13*i+ 3] |=  t[2] <<  2;
    r[13*i+ 4]  =  t[2] >>  6;
    r[13*i+ 4] |=  t[3] <<  7;
    r[13*i+ 5]  =  t[3] >>  1;
    r[13*i+ 6]  =  t[3] >>  9;
    r[13*i+ 6] |=  t[4] <<  4;
    r[13*i+ 7]  =  t[4] >>  4;
    r[13*i+ 8]  =  t[4] >> 12;
    r[13*i+ 8] |=  t[5] <<  1;
    r[13*i+ 9]  =  t[5] >>  7;
    r[13*i+ 9] |=  t[6] <<  6;
    r[13*i+10]  =  t[6] >>  2;
    r[13*i+11]  =  t[6] >> 10;
    r[13*i+11] |=  t[7] <<  3;
    r[13*i+12]  =  t[7] >>  5;
  }

  DBENCH_STOP(*tpack);
}

/*************************************************
* Name:        polyt0_unpack
*
* Description: Unpack polynomial t0 with coefficients in ]-2^{D-1}, 2^{D-1}].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void polyt0_unpack(poly *r, const uint8_t *a) {
  unsigned int i;
  DBENCH_START();

  for(i = 0; i < N/8; ++i) {
    r->coeffs[8*i+0]  = a[13*i+0];
    r->coeffs[8*i+0] |= (uint32_t)a[13*i+1] << 8;
    r->coeffs[8*i+0] &= 0x1FFF;

    r->coeffs[8*i+1]  = a[13*i+1] >> 5;
    r->coeffs[8*i+1] |= (uint32_t)a[13*i+2] << 3;
    r->coeffs[8*i+1] |= (uint32_t)a[13*i+3] << 11;
    r->coeffs[8*i+1] &= 0x1FFF;

    r->coeffs[8*i+2]  = a[13*i+3] >> 2;
    r->coeffs[8*i+2] |= (uint32_t)a[13*i+4] << 6;
    r->coeffs[8*i+2] &= 0x1FFF;

    r->coeffs[8*i+3]  = a[13*i+4] >> 7;
    r->coeffs[8*i+3] |= (uint32_t)a[13*i+5] << 1;
    r->coeffs[8*i+3] |= (uint32_t)a[13*i+6] << 9;
    r->coeffs[8*i+3] &= 0x1FFF;

    r->coeffs[8*i+4]  = a[13*i+6] >> 4;
    r->coeffs[8*i+4] |= (uint32_t)a[13*i+7] << 4;
    r->coeffs[8*i+4] |= (uint32_t)a[13*i+8] << 12;
    r->coeffs[8*i+4] &= 0x1FFF;

    r->coeffs[8*i+5]  = a[13*i+8] >> 1;
    r->coeffs[8*i+5] |= (uint32_t)a[13*i+9] << 7;
    r->coeffs[8*i+5] &= 0x1FFF;

    r->coeffs[8*i+6]  = a[13*i+9] >> 6;
    r->coeffs[8*i+6] |= (uint32_t)a[13*i+10] << 2;
    r->coeffs[8*i+6] |= (uint32_t)a[13*i+11] << 10;
    r->coeffs[8*i+6] &= 0x1FFF;

    r->coeffs[8*i+7]  = a[13*i+11] >> 3;
    r->coeffs[8*i+7] |= (uint32_t)a[13*i+12] << 5;
    r->coeffs[8*i+7] &= 0x1FFF;

    r->coeffs[8*i+0] = (1 << (D-1)) - r->coeffs[8*i+0];
    r->coeffs[8*i+1] = (1 << (D-1)) - r->coeffs[8*i+1];
    r->coeffs[8*i+2] = (1 << (D-1)) - r->coeffs[8*i+2];
    r->coeffs[8*i+3] = (1 << (D-1)) - r->coeffs[8*i+3];
    r->coeffs[8*i+4] = (1 << (D-1)) - r->coeffs[8*i+4];
    r->coeffs[8*i+5] = (1 << (D-1)) - r->coeffs[8*i+5];
    r->coeffs[8*i+6] = (1 << (D-1)) - r->coeffs[8*i+6];
    r->coeffs[8*i+7] = (1 << (D-1)) - r->coeffs[8*i+7];
  }

  DBENCH_STOP(*tpack);
}

/*************************************************
* Name:        polyz_pack
*
* Description: Bit-pack polynomial with coefficients
*              in [-(GAMMA1 - 1), GAMMA1].
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYZ_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void polyz_pack(uint8_t *r, const poly *a) {
  unsigned int i;
  uint32_t t[4];
  DBENCH_START();

#if GAMMA1 == (1 << 17)
  for(i = 0; i < N/4; ++i) {
    t[0] = GAMMA1 - a->coeffs[4*i+0];
    t[1] = GAMMA1 - a->coeffs[4*i+1];
    t[2] = GAMMA1 - a->coeffs[4*i+2];
    t[3] = GAMMA1 - a->coeffs[4*i+3];

    r[9*i+0]  = t[0];
    r[9*i+1]  = t[0] >> 8;
    r[9*i+2]  = t[0] >> 16;
    r[9*i+2] |= t[1] << 2;
    r[9*i+3]  = t[1] >> 6;
    r[9*i+4]  = t[1] >> 14;
    r[9*i+4] |= t[2] << 4;
    r[9*i+5]  = t[2] >> 4;
    r[9*i+6]  = t[2] >> 12;
    r[9*i+6] |= t[3] << 6;
    r[9*i+7]  = t[3] >> 2;
    r[9*i+8]  = t[3] >> 10;
  }
#elif GAMMA1 == (1 << 19)
  for(i = 0; i < N/2; ++i) {
    t[0] = GAMMA1 - a->coeffs[2*i+0];
    t[1] = GAMMA1 - a->coeffs[2*i+1];

    r[5*i+0]  = t[0];
    r[5*i+1]  = t[0] >> 8;
    r[5*i+2]  = t[0] >> 16;
    r[5*i+2] |= t[1] << 4;
    r[5*i+3]  = t[1] >> 4;
    r[5*i+4]  = t[1] >> 12;
  }
#endif

  DBENCH_STOP(*tpack);
}

/*************************************************
* Name:        polyz_unpack
*
* Description: Unpack polynomial z with coefficients
*              in [-(GAMMA1 - 1), GAMMA1].
*
* Arguments:   - poly *r: pointer to output polynomial
*              - const uint8_t *a: byte array with bit-packed polynomial
**************************************************/
void polyz_unpack(poly *r, const uint8_t *a) {
  unsigned int i;
  DBENCH_START();

#if GAMMA1 == (1 << 17)
  for(i = 0; i < N/4; ++i) {
    r->coeffs[4*i+0]  = a[9*i+0];
    r->coeffs[4*i+0] |= (uint32_t)a[9*i+1] << 8;
    r->coeffs[4*i+0] |= (uint32_t)a[9*i+2] << 16;
    r->coeffs[4*i+0] &= 0x3FFFF;

    r->coeffs[4*i+1]  = a[9*i+2] >> 2;
    r->coeffs[4*i+1] |= (uint32_t)a[9*i+3] << 6;
    r->coeffs[4*i+1] |= (uint32_t)a[9*i+4] << 14;
    r->coeffs[4*i+1] &= 0x3FFFF;

    r->coeffs[4*i+2]  = a[9*i+4] >> 4;
    r->coeffs[4*i+2] |= (uint32_t)a[9*i+5] << 4;
    r->coeffs[4*i+2] |= (uint32_t)a[9*i+6] << 12;
    r->coeffs[4*i+2] &= 0x3FFFF;

    r->coeffs[4*i+3]  = a[9*i+6] >> 6;
    r->coeffs[4*i+3] |= (uint32_t)a[9*i+7] << 2;
    r->coeffs[4*i+3] |= (uint32_t)a[9*i+8] << 10;
    r->coeffs[4*i+3] &= 0x3FFFF;

    r->coeffs[4*i+0] = GAMMA1 - r->coeffs[4*i+0];
    r->coeffs[4*i+1] = GAMMA1 - r->coeffs[4*i+1];
    r->coeffs[4*i+2] = GAMMA1 - r->coeffs[4*i+2];
    r->coeffs[4*i+3] = GAMMA1 - r->coeffs[4*i+3];
  }
#elif GAMMA1 == (1 << 19)
  for(i = 0; i < N/2; ++i) {
    r->coeffs[2*i+0]  = a[5*i+0];
    r->coeffs[2*i+0] |= (uint32_t)a[5*i+1] << 8;
    r->coeffs[2*i+0] |= (uint32_t)a[5*i+2] << 16;
    r->coeffs[2*i+0] &= 0xFFFFF;

    r->coeffs[2*i+1]  = a[5*i+2] >> 4;
    r->coeffs[2*i+1] |= (uint32_t)a[5*i+3] << 4;
    r->coeffs[2*i+1] |= (uint32_t)a[5*i+4] << 12;
    /* r->coeffs[2*i+1] &= 0xFFFFF; */ /* No effect, since we're anyway at 20 bits */

    r->coeffs[2*i+0] = GAMMA1 - r->coeffs[2*i+0];
    r->coeffs[2*i+1] = GAMMA1 - r->coeffs[2*i+1];
  }
#endif

  DBENCH_STOP(*tpack);
}

/*************************************************
* Name:        polyw1_pack
*
* Description: Bit-pack polynomial w1 with coefficients in [0,15] or [0,43].
*              Input coefficients are assumed to be standard representatives.
*
* Arguments:   - uint8_t *r: pointer to output byte array with at least
*                            POLYW1_PACKEDBYTES bytes
*              - const poly *a: pointer to input polynomial
**************************************************/
void polyw1_pack(uint8_t *r, const poly *a) {
  unsigned int i;
  DBENCH_START();

#if GAMMA2 == (Q-1)/88
  for(i = 0; i < N/4; ++i) {
    r[3*i+0]  = a->coeffs[4*i+0];
    r[3*i+0] |= a->coeffs[4*i+1] << 6;
    r[3*i+1]  = a->coeffs[4*i+1] >> 2;
    r[3*i+1] |= a->coeffs[4*i+2] << 4;
    r[3*i+2]  = a->coeffs[4*i+2] >> 4;
    r[3*i+2] |= a->coeffs[4*i+3] << 2;
  }
#elif GAMMA2 == (Q-1)/32
  for(i = 0; i < N/2; ++i)
    r[i] = a->coeffs[2*i+0] | (a->coeffs[2*i+1] << 4);
#endif

  DBENCH_STOP(*tpack);
}

#if GAMMA1 == (1 << 17)
static inline void pack_z_quad(uint8_t *r,
                               int32_t c0, int32_t c1,
                               int32_t c2, int32_t c3)
{
  uint32_t u0 = (uint32_t)(GAMMA1 - c0) & 0x3FFFFU;
  uint32_t u1 = (uint32_t)(GAMMA1 - c1) & 0x3FFFFU;
  uint32_t u2 = (uint32_t)(GAMMA1 - c2) & 0x3FFFFU;
  uint32_t u3 = (uint32_t)(GAMMA1 - c3) & 0x3FFFFU;

  r[0] = (uint8_t)u0;
  r[1] = (uint8_t)(u0 >> 8);
  r[2] = (uint8_t)((u0 >> 16) | (u1 << 2));
  r[3] = (uint8_t)(u1 >> 6);
  r[4] = (uint8_t)((u1 >> 14) | (u2 << 4));
  r[5] = (uint8_t)(u2 >> 4);
  r[6] = (uint8_t)((u2 >> 12) | (u3 << 6));
  r[7] = (uint8_t)(u3 >> 2);
  r[8] = (uint8_t)(u3 >> 10);
}

static inline void unpack_z_quad(const uint8_t *a,
                                 int32_t *c0, int32_t *c1,
                                 int32_t *c2, int32_t *c3)
{
  uint32_t u0 = (a[0] | ((uint32_t)a[1] << 8) | ((uint32_t)a[2] << 16)) & 0x3FFFFU;
  uint32_t u1 = ((a[2] >> 2) | ((uint32_t)a[3] << 6) | ((uint32_t)a[4] << 14)) & 0x3FFFFU;
  uint32_t u2 = ((a[4] >> 4) | ((uint32_t)a[5] << 4) | ((uint32_t)a[6] << 12)) & 0x3FFFFU;
  uint32_t u3 = ((a[6] >> 6) | ((uint32_t)a[7] << 2) | ((uint32_t)a[8] << 10)) & 0x3FFFFU;

  *c0 = (int32_t)GAMMA1 - (int32_t)u0;
  *c1 = (int32_t)GAMMA1 - (int32_t)u1;
  *c2 = (int32_t)GAMMA1 - (int32_t)u2;
  *c3 = (int32_t)GAMMA1 - (int32_t)u3;
}
#elif GAMMA1 == (1 << 19)
static inline void pack_z_pair(uint8_t *r, int32_t c0, int32_t c1)
{
  uint32_t u0 = (uint32_t)(GAMMA1 - c0) & 0xFFFFFU;
  uint32_t u1 = (uint32_t)(GAMMA1 - c1) & 0xFFFFFU;

  r[0] = (uint8_t)u0;
  r[1] = (uint8_t)(u0 >> 8);
  r[2] = (uint8_t)((u0 >> 16) | (u1 << 4));
  r[3] = (uint8_t)(u1 >> 4);
  r[4] = (uint8_t)(u1 >> 12);
}

static inline void unpack_z_pair(const uint8_t *a, int32_t *c0, int32_t *c1)
{
  uint32_t u0 = (a[0] | ((uint32_t)a[1] << 8) | ((uint32_t)a[2] << 16)) & 0xFFFFFU;
  uint32_t u1 = ((a[2] >> 4) | ((uint32_t)a[3] << 4) | ((uint32_t)a[4] << 12));

  *c0 = (int32_t)GAMMA1 - (int32_t)u0;
  *c1 = (int32_t)GAMMA1 - (int32_t)u1;
}
#endif

/*************************************************
* Name:        polyz_unpack_add
*
* Description: Unpack polynomial z/y in [-(GAMMA1 - 1), GAMMA1] and add
*              in-place into r without allocating a second polynomial buffer.
**************************************************/
void polyz_unpack_add(poly *r, const uint8_t *a)
{
  unsigned int i;
#if GAMMA1 == (1 << 17)
  int32_t c0, c1, c2, c3;
  for(i = 0; i < N/4; ++i) {
    unpack_z_quad(&a[9*i], &c0, &c1, &c2, &c3);
    r->coeffs[4*i+0] += c0;
    r->coeffs[4*i+1] += c1;
    r->coeffs[4*i+2] += c2;
    r->coeffs[4*i+3] += c3;
  }
#elif GAMMA1 == (1 << 19)
  int32_t c0, c1;
  for(i = 0; i < N/2; ++i) {
    unpack_z_pair(&a[5*i], &c0, &c1);
    r->coeffs[2*i+0] += c0;
    r->coeffs[2*i+1] += c1;
  }
#endif
}

/* ASM fused public matrix A rejection-sampler + Montgomery MAC (poly_asm.S) */
extern unsigned int rej_uniform_set_block_fast_asm(int32_t *acc, const int32_t *v,
                                                   const uint32_t *buf42);
extern unsigned int rej_uniform_acc_block_fast_asm(int32_t *acc, const int32_t *v,
                                                   const uint32_t *buf42);
extern unsigned int rej_uniform_set_block_tail_asm(int32_t *acc, const int32_t *v,
                                                   const uint32_t *buf42, unsigned int rem);
extern unsigned int rej_uniform_acc_block_tail_asm(int32_t *acc, const int32_t *v,
                                                   const uint32_t *buf42, unsigned int rem);
extern void poly_sub_sparse_mul_asm(int32_t *acc, const int32_t *t1,
                                    const uint8_t *pos_arr, const uint32_t neg_words[2]);

/*************************************************
* Name:        poly_uniform_pointwise_acc_montgomery
*
* Description: Stream matrix entry A[i][j] from SHAKE128(rho|nonce) in
*              persistent bit-interleaved IR and fuse 3-word->4-coeff rejection
*              sampling with Montgomery multiply-accumulate in ASM.
*              First 4 blocks (max 4*56 = 224 < 256) skip the bound check.
**************************************************/
void poly_uniform_pointwise_acc_montgomery(poly *acc,
                                           const poly *v,
                                           const uint8_t rho[SEEDBYTES],
                                           uint16_t nonce,
                                           keccak_state *st,
                                           uint32_t buf42[SHAKE128_RATE / 4],
                                           int init)
{
  unsigned int ctr = 0;
  unsigned int blk;

  stream128_init(st, rho, nonce);
  for(blk = 0; blk < 4; ++blk) {
    KeccakF1600_StatePermute_ir(st->s);
    keccak_squeeze_lanes_ir((uint8_t *)buf42, st->s, SHAKE128_RATE / 8);
    if(init)
      ctr += rej_uniform_set_block_fast_asm(acc->coeffs + ctr, v->coeffs + ctr, buf42);
    else
      ctr += rej_uniform_acc_block_fast_asm(acc->coeffs + ctr, v->coeffs + ctr, buf42);
  }
  while(ctr < N) {
    KeccakF1600_StatePermute_ir(st->s);
    keccak_squeeze_lanes_ir((uint8_t *)buf42, st->s, SHAKE128_RATE / 8);
    if(init)
      ctr += rej_uniform_set_block_tail_asm(acc->coeffs + ctr, v->coeffs + ctr, buf42, N - ctr);
    else
      ctr += rej_uniform_acc_block_tail_asm(acc->coeffs + ctr, v->coeffs + ctr, buf42, N - ctr);
  }
}

/*************************************************
* Name:        poly_uniform_eta_stream
*
* Description: Streaming poly_uniform_eta using persistent IR sponge.
**************************************************/
void poly_uniform_eta_stream(poly *a,
                             const uint8_t seed[CRHBYTES],
                             uint16_t nonce,
                             keccak_state *st)
{
  unsigned int ctr = 0;
  uint8_t buf[SHAKE256_RATE];

  stream256_init(st, seed, nonce);
  while(ctr < N) {
    KeccakF1600_StatePermute_ir(st->s);
    keccak_squeeze_lanes_ir(buf, st->s, SHAKE256_RATE / 8);
    ctr += rej_eta(a->coeffs + ctr, N - ctr, buf, SHAKE256_RATE);
  }
}

static void poly_uniform_gamma1_common(poly *a,
                                       const uint8_t seed[CRHBYTES],
                                       uint16_t nonce,
                                       keccak_state *st,
                                       int add)
{
  uint8_t sbytes[SHAKE256_RATE];
  unsigned int pos = SHAKE256_RATE;
  unsigned int i, k;
#if GAMMA1 == (1 << 17)
  const unsigned int step = 9;
  const unsigned int niter = N / 4;
  uint8_t tmp[9];
  int32_t c0, c1, c2, c3;
#elif GAMMA1 == (1 << 19)
  const unsigned int step = 5;
  const unsigned int niter = N / 2;
  uint8_t tmp[5];
  int32_t c0, c1;
#endif
  const uint8_t *p;

  stream256_init(st, seed, nonce);
  for(i = 0; i < niter; ++i) {
    if(pos + step <= SHAKE256_RATE) {
      p = sbytes + pos;
      pos += step;
    } else {
      for(k = 0; k < step; ++k) {
        if(pos >= SHAKE256_RATE) {
          KeccakF1600_StatePermute_ir(st->s);
          keccak_squeeze_lanes_ir(sbytes, st->s, SHAKE256_RATE / 8);
          pos = 0;
        }
        tmp[k] = sbytes[pos++];
      }
      p = tmp;
    }

#if GAMMA1 == (1 << 17)
    unpack_z_quad(p, &c0, &c1, &c2, &c3);
    if(add) {
      a->coeffs[4*i+0] += c0;
      a->coeffs[4*i+1] += c1;
      a->coeffs[4*i+2] += c2;
      a->coeffs[4*i+3] += c3;
    } else {
      a->coeffs[4*i+0] = c0;
      a->coeffs[4*i+1] = c1;
      a->coeffs[4*i+2] = c2;
      a->coeffs[4*i+3] = c3;
    }
#elif GAMMA1 == (1 << 19)
    unpack_z_pair(p, &c0, &c1);
    if(add) {
      a->coeffs[2*i+0] += c0;
      a->coeffs[2*i+1] += c1;
    } else {
      a->coeffs[2*i+0] = c0;
      a->coeffs[2*i+1] = c1;
    }
#endif
  }
}

void poly_uniform_gamma1_stream(poly *a,
                                const uint8_t seed[CRHBYTES],
                                uint16_t nonce,
                                keccak_state *st)
{
  poly_uniform_gamma1_common(a, seed, nonce, st, 0);
}

void poly_uniform_gamma1_add_stream(poly *a,
                                    const uint8_t seed[CRHBYTES],
                                    uint16_t nonce,
                                    keccak_state *st)
{
  poly_uniform_gamma1_common(a, seed, nonce, st, 1);
}

void poly_challenge_stream(poly *c,
                           const uint8_t seed[CTILDEBYTES],
                           keccak_state *st)
{
  unsigned int i, b, pos;
  uint64_t signs;
  uint8_t buf[SHAKE256_RATE];

  shake256_init(st);
  shake256_absorb(st, seed, CTILDEBYTES);
  shake256_finalize(st);
  KeccakF1600_StatePermute_ir(st->s);
  keccak_squeeze_lanes_ir(buf, st->s, SHAKE256_RATE / 8);

  signs = 0;
  for(i = 0; i < 8; ++i)
    signs |= (uint64_t)buf[i] << 8*i;
  pos = 8;

  for(i = 0; i < N; ++i)
    c->coeffs[i] = 0;
  for(i = N - TAU; i < N; ++i) {
    do {
      if(pos >= SHAKE256_RATE) {
        KeccakF1600_StatePermute_ir(st->s);
        keccak_squeeze_lanes_ir(buf, st->s, SHAKE256_RATE / 8);
        pos = 0;
      }
      b = buf[pos++];
    } while(b > i);

    c->coeffs[i] = c->coeffs[b];
    c->coeffs[b] = 1 - 2*(int32_t)(signs & 1U);
    signs >>= 1;
  }
}

void poly_challenge_compact(uint8_t pos_arr[TAU],
                            uint64_t *neg_mask,
                            const uint8_t seed[CTILDEBYTES],
                            keccak_state *st,
                            poly *scratch)
{
  unsigned int i, cnt = 0;
  uint64_t mask = 0;

  poly_challenge_stream(scratch, seed, st);
  for(i = 0; i < N; ++i) {
    if(scratch->coeffs[i] != 0) {
      if(scratch->coeffs[i] < 0)
        mask |= (1ULL << cnt);
      pos_arr[cnt++] = (uint8_t)i;
    }
  }
  *neg_mask = mask;
}

void poly_sub_sparse_mul(poly *acc,
                         const poly *t1_shifted,
                         const uint8_t pos_arr[TAU],
                         uint64_t neg_mask)
{
  uint32_t neg_words[2];
  neg_words[0] = (uint32_t)neg_mask;
  neg_words[1] = (uint32_t)(neg_mask >> 32);
  poly_sub_sparse_mul_asm(acc->coeffs, t1_shifted->coeffs, pos_arr, neg_words);
}

void poly_decompose_pack_w1(uint8_t w1_row[POLYW1_PACKEDBYTES], const poly *w)
{
  unsigned int i;
  int32_t tmp0;

#if GAMMA2 == (Q-1)/88
  int32_t h0, h1, h2, h3;
  for(i = 0; i < N/4; ++i) {
    h0 = decompose(&tmp0, w->coeffs[4*i+0]);
    h1 = decompose(&tmp0, w->coeffs[4*i+1]);
    h2 = decompose(&tmp0, w->coeffs[4*i+2]);
    h3 = decompose(&tmp0, w->coeffs[4*i+3]);
    w1_row[3*i+0] = (uint8_t)(h0 | (h1 << 6));
    w1_row[3*i+1] = (uint8_t)((h1 >> 2) | (h2 << 4));
    w1_row[3*i+2] = (uint8_t)((h2 >> 4) | (h3 << 2));
  }
#elif GAMMA2 == (Q-1)/32
  int32_t h0, h1;
  for(i = 0; i < N/2; ++i) {
    h0 = decompose(&tmp0, w->coeffs[2*i+0]);
    h1 = decompose(&tmp0, w->coeffs[2*i+1]);
    w1_row[i] = (uint8_t)(h0 | (h1 << 4));
  }
#endif
}

#if GAMMA2 == (Q-1)/32
static inline void pack_w0_oct(uint8_t r[19], const int32_t c[8])
{
  uint32_t u0 = (uint32_t)(GAMMA2 - c[0]) & 0x7FFFFU;
  uint32_t u1 = (uint32_t)(GAMMA2 - c[1]) & 0x7FFFFU;
  uint32_t u2 = (uint32_t)(GAMMA2 - c[2]) & 0x7FFFFU;
  uint32_t u3 = (uint32_t)(GAMMA2 - c[3]) & 0x7FFFFU;
  uint32_t u4 = (uint32_t)(GAMMA2 - c[4]) & 0x7FFFFU;
  uint32_t u5 = (uint32_t)(GAMMA2 - c[5]) & 0x7FFFFU;
  uint32_t u6 = (uint32_t)(GAMMA2 - c[6]) & 0x7FFFFU;
  uint32_t u7 = (uint32_t)(GAMMA2 - c[7]) & 0x7FFFFU;

  r[0]  = (uint8_t)u0;
  r[1]  = (uint8_t)(u0 >> 8);
  r[2]  = (uint8_t)((u0 >> 16) | (u1 << 3));
  r[3]  = (uint8_t)(u1 >> 5);
  r[4]  = (uint8_t)((u1 >> 13) | (u2 << 6));
  r[5]  = (uint8_t)(u2 >> 2);
  r[6]  = (uint8_t)(u2 >> 10);
  r[7]  = (uint8_t)((u2 >> 18) | (u3 << 1));
  r[8]  = (uint8_t)(u3 >> 7);
  r[9]  = (uint8_t)((u3 >> 15) | (u4 << 4));
  r[10] = (uint8_t)(u4 >> 4);
  r[11] = (uint8_t)((u4 >> 12) | (u5 << 7));
  r[12] = (uint8_t)(u5 >> 1);
  r[13] = (uint8_t)(u5 >> 9);
  r[14] = (uint8_t)((u5 >> 17) | (u6 << 2));
  r[15] = (uint8_t)(u6 >> 6);
  r[16] = (uint8_t)((u6 >> 14) | (u7 << 5));
  r[17] = (uint8_t)(u7 >> 3);
  r[18] = (uint8_t)(u7 >> 11);
}

static inline void unpack_w0_oct(int32_t c[8], const uint8_t a[19])
{
  uint32_t u0 = (a[0] | ((uint32_t)a[1] << 8) | ((uint32_t)a[2] << 16)) & 0x7FFFFU;
  uint32_t u1 = ((a[2] >> 3) | ((uint32_t)a[3] << 5) | ((uint32_t)a[4] << 13)) & 0x7FFFFU;
  uint32_t u2 = ((a[4] >> 6) | ((uint32_t)a[5] << 2) | ((uint32_t)a[6] << 10) | ((uint32_t)a[7] << 18)) & 0x7FFFFU;
  uint32_t u3 = ((a[7] >> 1) | ((uint32_t)a[8] << 7) | ((uint32_t)a[9] << 15)) & 0x7FFFFU;
  uint32_t u4 = ((a[9] >> 4) | ((uint32_t)a[10] << 4) | ((uint32_t)a[11] << 12)) & 0x7FFFFU;
  uint32_t u5 = ((a[11] >> 7) | ((uint32_t)a[12] << 1) | ((uint32_t)a[13] << 9) | ((uint32_t)a[14] << 17)) & 0x7FFFFU;
  uint32_t u6 = ((a[14] >> 2) | ((uint32_t)a[15] << 6) | ((uint32_t)a[16] << 14)) & 0x7FFFFU;
  uint32_t u7 = ((a[16] >> 5) | ((uint32_t)a[17] << 3) | ((uint32_t)a[18] << 11)) & 0x7FFFFU;

  c[0] = (int32_t)GAMMA2 - (int32_t)u0;
  c[1] = (int32_t)GAMMA2 - (int32_t)u1;
  c[2] = (int32_t)GAMMA2 - (int32_t)u2;
  c[3] = (int32_t)GAMMA2 - (int32_t)u3;
  c[4] = (int32_t)GAMMA2 - (int32_t)u4;
  c[5] = (int32_t)GAMMA2 - (int32_t)u5;
  c[6] = (int32_t)GAMMA2 - (int32_t)u6;
  c[7] = (int32_t)GAMMA2 - (int32_t)u7;
}
#endif

void poly_decompose_pack_w0_w1(uint8_t w0_packed[POLYW0_PACKEDBYTES],
                               uint8_t w1_row[POLYW1_PACKEDBYTES],
                               const poly *w)
{
  unsigned int i;

#if GAMMA2 == (Q-1)/88
  int32_t l0, l1, l2, l3;
  int32_t h0, h1, h2, h3;
  for(i = 0; i < N/4; ++i) {
    h0 = decompose(&l0, w->coeffs[4*i+0]);
    h1 = decompose(&l1, w->coeffs[4*i+1]);
    h2 = decompose(&l2, w->coeffs[4*i+2]);
    h3 = decompose(&l3, w->coeffs[4*i+3]);
    w1_row[3*i+0] = (uint8_t)(h0 | (h1 << 6));
    w1_row[3*i+1] = (uint8_t)((h1 >> 2) | (h2 << 4));
    w1_row[3*i+2] = (uint8_t)((h2 >> 4) | (h3 << 2));
    pack_z_quad(&w0_packed[9*i], l0, l1, l2, l3);
  }
#elif GAMMA2 == (Q-1)/32
  int32_t l[8];
  int32_t h0, h1;
  unsigned int k;
  for(i = 0; i < N/8; ++i) {
    for(k = 0; k < 4; ++k) {
      h0 = decompose(&l[2*k+0], w->coeffs[8*i+2*k+0]);
      h1 = decompose(&l[2*k+1], w->coeffs[8*i+2*k+1]);
      w1_row[4*i+k] = (uint8_t)(h0 | (h1 << 4));
    }
    pack_w0_oct(&w0_packed[19*i], l);
  }
#endif
}

static inline uint32_t chknorm_coeff(int32_t r, int32_t bound)
{
  int32_t abs_r = r >> 31;
  abs_r = r - (abs_r & (2 * r));
  return (uint32_t)(bound - 1 - abs_r) >> 31;
}

int poly_w0_sub_reduce_chknorm_repack(uint8_t w0_packed[POLYW0_PACKEDBYTES],
                                      const poly *cs2,
                                      int32_t bound)
{
  unsigned int i;
  uint32_t fail = 0;

#if GAMMA2 == (Q-1)/88
  int32_t c0, c1, c2, c3;
  for(i = 0; i < N/4; ++i) {
    unpack_z_quad(&w0_packed[9*i], &c0, &c1, &c2, &c3);
    c0 = reduce32(c0 - cs2->coeffs[4*i+0]);
    c1 = reduce32(c1 - cs2->coeffs[4*i+1]);
    c2 = reduce32(c2 - cs2->coeffs[4*i+2]);
    c3 = reduce32(c3 - cs2->coeffs[4*i+3]);
    fail |= chknorm_coeff(c0, bound);
    fail |= chknorm_coeff(c1, bound);
    fail |= chknorm_coeff(c2, bound);
    fail |= chknorm_coeff(c3, bound);
    pack_z_quad(&w0_packed[9*i], c0, c1, c2, c3);
  }
#elif GAMMA2 == (Q-1)/32
  int32_t c[8];
  unsigned int k;
  for(i = 0; i < N/8; ++i) {
    unpack_w0_oct(c, &w0_packed[19*i]);
    for(k = 0; k < 8; ++k) {
      c[k] = reduce32(c[k] - cs2->coeffs[8*i+k]);
      fail |= chknorm_coeff(c[k], bound);
    }
    pack_w0_oct(&w0_packed[19*i], c);
  }
#endif
  return (int)fail;
}

unsigned int poly_make_hint_w0_packed(uint8_t h_bits_row[N / 8],
                                      const uint8_t w0_packed[POLYW0_PACKEDBYTES],
                                      const uint8_t w1_row[POLYW1_PACKEDBYTES],
                                      const poly *ct0)
{
  unsigned int i, s = 0;

#if GAMMA2 == (Q-1)/88
  int32_t r0, r1, r2, r3;
  int32_t h0, h1, h2, h3;
  unsigned int b0, b1, b2, b3;
  for(i = 0; i < N/4; ++i) {
    unpack_z_quad(&w0_packed[9*i], &r0, &r1, &r2, &r3);
    h0 = w1_row[3*i+0] & 0x3F;
    h1 = ((w1_row[3*i+0] >> 6) | (w1_row[3*i+1] << 2)) & 0x3F;
    h2 = ((w1_row[3*i+1] >> 4) | (w1_row[3*i+2] << 4)) & 0x3F;
    h3 = (w1_row[3*i+2] >> 2) & 0x3F;
    b0 = make_hint(r0 + ct0->coeffs[4*i+0], h0);
    b1 = make_hint(r1 + ct0->coeffs[4*i+1], h1);
    b2 = make_hint(r2 + ct0->coeffs[4*i+2], h2);
    b3 = make_hint(r3 + ct0->coeffs[4*i+3], h3);
    h_bits_row[i >> 1] |= (uint8_t)((b0 | (b1 << 1) | (b2 << 2) | (b3 << 3)) << (4 * (i & 1U)));
    s += b0 + b1 + b2 + b3;
  }
#elif GAMMA2 == (Q-1)/32
  int32_t r[8];
  unsigned int k, bits, b0, b1;
  for(i = 0; i < N/8; ++i) {
    unpack_w0_oct(r, &w0_packed[19*i]);
    bits = 0;
    for(k = 0; k < 4; ++k) {
      int32_t h0 = w1_row[4*i+k] & 0x0F;
      int32_t h1 = w1_row[4*i+k] >> 4;
      b0 = make_hint(r[2*k+0] + ct0->coeffs[8*i+2*k+0], h0);
      b1 = make_hint(r[2*k+1] + ct0->coeffs[8*i+2*k+1], h1);
      bits |= (b0 << (2*k)) | (b1 << (2*k+1));
      s += b0 + b1;
    }
    h_bits_row[i] = (uint8_t)bits;
  }
#endif
  return s;
}
