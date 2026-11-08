# Code Requirements 

- It must not have any secret-dependent branches or access to memory at secret-dependent locations (timing attack resistance).
- The submitted software must offer the same functionality as the reference implementations, i.e., all tests must pass.
- The assembly-optimized functions must be faster than the C reference implementations.
- Meet the specific minimum requirements for each project listed below.

## SHAKE256

- Write the Keccak-f[1600] permutation in assembly
- Permutation (binary) code size limit: 4 096 bytes (no round unrolling)
- Must be faster than C reference implementation

## ECDH25519

- < 35000000 cycles for ECDH scalarmult_base and < 32000000 cycles for ECDH scalarmult

## ML-KEM

- Write the Number Theoretic Transform (NTT) in assembly
- NTT code size limit: 1 024 bytes (excluding twiddle factors)
- Write at least two other polynomial functions in assembly
- Each assembly function must achieve speedup over C reference

## ML-DSA

- Optimize total stack usage of ML-DSA-65 to at most 32 KiB for all operations
- Write at least 2 polynomial functions in assembly
- Each assembly function must achieve speedup over C reference