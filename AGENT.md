# Final Project Cryptographic Engineering

## Assignement

Optimize cryptographic algorithms for Arm Cortex-M4 microcontrollers.
The repository contains four projects in two parts. Part A is classical cryptography, SHAKE256 and ECDH25519; Part B is post-quantum cryptography, ML-KEM and ML-DSA. You pick one project from each part and optimize it for the STM32F407, writing assembly where it pays off. Both parts are described in detail under Project Overview below

## Submission

There are three submissions, all via NTU COOL:
- Project Part A, November 15: an archive (zip, tar.bz2) containing your Part A code. No report is required.
- Presentation slides, the day before you present: your slides as a pdf.
- Final submission, December 27: an archive containing your complete code for both parts, and a pdf report of at most 20 pages describing your optimization techniques and results for both parts.

## Project Overview

The repository contains four cryptographic reference implementations organized into two parts:

Part A: Classical Cryptography
- SHAKE256: Extensible-output hash function based on the Keccak permutation (FIPS202)
- ECDH25519: Elliptic curve Diffie-Hellman key exchange using Curve25519
Part B: Post-Quantum Cryptography
- ML-KEM: Module-Lattice-based Key Encapsulation Mechanism (FIPS203)
- ML-DSA: Module-Lattice-based Digital Signature Algorithm (FIPS204)
Completion Requirements: complete 1 project from Part A and 1 project from Part B.

### Building and Running

Navigate to any project directory and use these commands:

**Never Run on Hardware without Testing on Emulation First**
**Never Run on Hardware if not asked to do so by the instructor, the hardware may be not connected**

**QEMU (Emulation)**:
```bash
cd ml-dsa/                    # or any project directory
make PLATFORM=qemu            # Build
make run-qemu PLATFORM=qemu   # Build and run
```

**STM32F407 (Hardware)**:
```bash
cd ml-dsa/                      # or any project directory  
make PLATFORM=stm32             # Build
make flash-stm32 PLATFORM=stm32 # Build and flash to hardware
```

**Code Size Analysis**:
```bash
cd ml-dsa/                      # or any project directory
make size PLATFORM=qemu         # Analyze code size (works with any platform)
```

### Test All Final Projects
```bash
./run-all-tests.sh            # Run tests for all four final projects
```
When implementing one algorithm, always test it with Emulation.

For more about the project see :

- [Requirements](docs/requirements.md)
- [Hints](docs/hints.md)
