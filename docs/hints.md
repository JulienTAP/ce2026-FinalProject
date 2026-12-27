# Optimization Hints

## SHAKE256

- Focus on the Keccak permutation: this is the performance bottleneck
- Consider bit-interleaved representation for efficient rotation operations
- The permutation does not need to be performed in-place
- Avoid unrolling multiple rounds to stay within code size limits

## ECDH25519

Before optimizing, investigate and eliminate timing leaks (secret-dependent branches/memory
access). Optimization opportunities include:
- Optimized field arithmetic using larger radix (e.g., radix-225.5)
- Specialized base-point scalar multiplication
- Efficient group arithmetic and point representations
- Montgomery ladder for scalar multiplication

## ML-KEM

- NTT and Keccak are the most critical function for performance
- Consider polynomial multiplication, addition/subtraction operations
- Look at compression/decompression functions for additional speedup
- Profile the code to identify other bottlenecks
- You may want to use a fast Keccak implementation available in the literature (no code size constraints)

## ML-DSA

- Use stack measurement tools to identify high stack usage functions
- Consider in-place operations and buffer reuse
- Optimize polynomial operations for both speed and stack usage
- The NTT and polynomial arithmetic are good assembly targets
- You may want to use a fast Keccak implementation available in the literature (no code size constraints)