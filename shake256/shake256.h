#ifndef SHAKE256_H
#define SHAKE256_H

#include <stddef.h>
#include <stdint.h>

#define SHAKE256_RATE 136

void shake256_absorb(uint64_t state[25], const uint8_t *input, size_t inlen);

void shake256_squeezeblocks(uint8_t *output, size_t nblocks, uint64_t state[25]);

void shake256(uint8_t *output, size_t outlen, const uint8_t *input, size_t inlen);

/* Assembly (keccakf1600.S). */
void KeccakF1600_StatePermute(uint64_t *state);
void KeccakF1600_StatePermute_ir(uint64_t *state_ir);
void keccak_absorb_lanes_ir(uint64_t *state_ir, const uint8_t *in, size_t nlanes);
void keccak_squeeze_lanes_ir(uint8_t *out, const uint64_t *state_ir, size_t nlanes);

/* C reference. */
void KeccakF1600_StatePermute_c(uint64_t *state);

#endif