#ifndef NTT_H
#define NTT_H

#include <stdint.h>
#include "params.h"

#define ntt DILITHIUM_NAMESPACE(ntt)
void ntt(int32_t a[N]);

#define invntt_tomont DILITHIUM_NAMESPACE(invntt_tomont)
void invntt_tomont(int32_t a[N]);

#define ntt_c DILITHIUM_NAMESPACE(ntt_c)
void ntt_c(int32_t a[N]);

#define invntt_tomont_c DILITHIUM_NAMESPACE(invntt_tomont_c)
void invntt_tomont_c(int32_t a[N]);

#endif
