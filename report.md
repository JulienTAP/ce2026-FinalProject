---
title: "Optimizing SHAKE256 and ML-DSA-65"
subtitle: "Cryptographic Engineering 2026 — Final Project Report"
author: "Julien TAP (A15922101)"
date: "December 2026"
geometry: "a4paper, margin=1.9cm"
fontsize: 10pt
toc: true
toc-depth: 3
toc-title: "Table of Contents"
colorlinks: true
linkcolor: "MidnightBlue"
urlcolor: "MidnightBlue"
header-includes:
  - |
    ```{=latex}
    \usepackage{fontspec}
    \newfontfamily\cjkfont{Noto Serif CJK TC}
    \newcommand{\cjk}[1]{{\cjkfont #1}}
    ```
  - \usepackage{booktabs}
  - \usepackage{float}
  - \usepackage{xcolor}
  - \usepackage{needspace}
  - \usepackage{enumitem}
  - \setlist{itemsep=1.5pt, topsep=2pt, parsep=0pt}
  - \usepackage{fancyhdr}
  - \pagestyle{fancy}
  - \fancyhf{}
  - \fancyhead[L]{\small\textcolor{gray}{CE2026 Final Project — SHAKE256 \& ML-DSA-65}}
  - \fancyhead[R]{\small\textcolor{gray}{Julien TAP (A15922101)}}
  - \fancyfoot[C]{\small\thepage}
  - \renewcommand{\headrulewidth}{0.4pt}
  - \setlength{\parskip}{3pt}
  - \setlength{\emergencystretch}{3em}
---

## 1. Introduction & Summary

This report presents the implementation and optimization of **SHAKE256** (Part A) and **ML-DSA-65** (Part B) on STM32F407:

- **Part A — SHAKE256**: Assembly Keccak-$f$[1600] under a 4 KiB code-size limit with no round unrolling (168 MHz).
- **Part B — ML-DSA-65**: Stack reduction ($\le 32$ KiB) and assembly acceleration of polynomial arithmetic and Keccak streaming (24 MHz).

All builds use **0 B** of static RAM (`.bss`).

+------------------+-------------------------+----------------------------------------+---------------------------------------------------------------------+
| Part             | Target                  | Baseline                               | Current                                                             |
+==================+=========================+========================================+=====================================================================+
| **Part A** \     | Keccak < C ref \        | `Keccak`: 19,714 cyc. (C) \            | `Keccak`: **13,061 cyc.** (**1.51×**) \                             |
| SHAKE256         | Code $\le 4$ KiB \      | `SHAKE256`: 278,818 cyc. \             | `SHAKE256`: **181,905 cyc.** (**−34.8%**) \                         |
|                  | No unrolling            | `.S.o` size: 2,332 B \vspace{4pt}      | `.S.o` size: **2,420 B**                                            |
+------------------+-------------------------+----------------------------------------+---------------------------------------------------------------------+
| **Part B** \     | Stack $\le 32$ KiB \    | Stack (`kp`/`sign`/`ver`): \           | Stack: **3,012 / 7,616 / 3,208 B** \                                |
| ML-DSA-65        | $\ge 2$ ASM > C         | 61,112 / 79,784 / 57,920 B \           | (**−95.1% / −90.5% / −94.5%**) \                                    |
|                  |                         | `kp`/`ver`: 4.03M/3.83M cyc. \         | `kp`/`ver`: **2.82M/3.22M** (**−29.9/−15.9%**) \                    |
|                  |                         | `sign` (det): 25.16M cyc. \            | `sign` (det): **16.40M cyc.** (**−34.8%**) \                        |
|                  |                         | Poly core: C reference                 | 4 ASM poly: **2.37–4.40×**                                          |
+------------------+-------------------------+----------------------------------------+---------------------------------------------------------------------+

## 2. Part A — SHAKE256 & Keccak-$f$[1600]

### 2.1 Initial Bit-Interleaved Baseline

On a 32-bit core, rotating 64-bit Keccak lanes directly requires multi-instruction shift-and-OR sequences. Using the **bit-interleaved representation**, each 64-bit lane $A[x,y]$ is split into two 32-bit words $E$ (even bits) and $O$ (odd bits), reducing every 64-bit left rotation by $r$ to two single-cycle 32-bit rotations (with an $(E,O)$ swap when $r$ is odd):
$$\operatorname{rol}_{64}(E,O;\, 2k) = (\operatorname{rol}_{32}(E,k),\; \operatorname{rol}_{32}(O,k)), \qquad \operatorname{rol}_{64}(E,O;\, 2k+1) = (\operatorname{rol}_{32}(O,k+1),\; \operatorname{rol}_{32}(E,k)).$$

My first assembly baseline used a 200-byte ping-pong scratch buffer and fused $\rho, \pi, \chi, \iota$ row-by-row in a single 24-round rolled loop (2,332 B), reaching **18,092 cycles** (1.09× vs C) and **278,818 cycles** on `SHAKE256` (1 KiB). Profiling exposed three bottlenecks:

1. **~48 explicit `ror` instructions per round** (1,152 wasted cycles per permutation) instead of folding shifts into the barrel shifter.
2. **High register pressure** from processing $E$ and $O$ together (repeated stack reloads of $D[0..4]$ and reloading all 50 words for $\theta_c$ every round).
3. **Full 25-lane conversion** on every permutation call, even though SHAKE256 only reads or writes 17 rate lanes per block.

\needspace{8\baselineskip}

### 2.2 Optimizations

I redesigned `shake256/keccakf1600.S` and `shake256/shake256.c` around five combined optimizations:

1. **Half-Plane Processing**: The 200-byte state is split into two contiguous 100-byte planes (`E[0..24]` at `+0..96`, `O[0..24]` at `+100..196`). Since $\chi$ operates independently on even and odd planes, processing the 25 even words followed by the 25 odd words frees `r2..r6` for the 5 active row words (`B0..B4`), `r7` as low-register scratch, and `r8..r12` for next-round column parities.
2. **Round-Invariant Fixed-Point Lazy Rotation (0 explicit `ror`s/round)**: Instead of rotating words back to offset 0 after $\rho$, each word keeps a fixed rotation debt $(f_e[x,y], f_o[x,y]) \bmod 32$, and rotation differences are absorbed for free by the barrel shifter of `eor` and `bic`:
   ```asm
   bic   r7, r5, r4, ror #sh_bic   /* 1 cycle: rotation fused into operand2 */
   eor   r7, r2, r7, ror #sh_eor   /* 1 cycle: output inherits target debt  */
   ```
   Each XOR in $\theta_d$ and $\chi$ provides a binary choice of which operand is shifted. An offline Python search over all $2^{20}$ choices anchored at row $y = 0$ found **65,926 exact fixed points** where every cycle sums to $0 \bmod 32$. Selecting the solution maximizing zero-shift 16-bit `eors`/`bics` instructions eliminated **all explicit `ror`s** (`48 → 0`) inside a single rolled loop.
3. **Early Parity (Fused $\theta_c$ inside $\chi$)**: Each $\chi$ output (after $\iota$ on lane $(0,0)$) is immediately XORed into the next round's parity accumulators `r8..r12`, eliminating **$23 \times 50 = 1{,}150$ loads** across rounds 1–23.
4. **168 MHz Code Density Tuning**: At 168 MHz (5 Flash wait states, 1 KiB ART cache), any rolled round loop exceeding 1 KiB is **Flash fetch-bound** (~2.5 B/cycle):
   - My first FPU-register version (`.Lround` = 1,492 B) took 15,700 cycles (`KeccakF1600`) and 221,792 cycles (`SHAKE256`).
   - Placing `D[0..9]` and `Ce[0..4]` on `[sp + 0..56]` (2-byte `ldr`/`str`), offsetting `r1` by `+100` for the odd half-pass so all 50 stores are 16-bit, scheduling `x = 0` last in row $y = 0$ for a 6-byte Iota, post-incrementing `rc_ptr` in `lr` (`ldr r2, [lr], #4`), and aligning loops to 16-byte Flash lines (`.balign 16`) shrank `.Lround` to **1,198 B** (75 Flash lines, zero FPU instructions).
5. **Persistent Bit-Interleaved Sponge & 18-Instruction Interleaving**: `shake256.c` keeps the sponge state in rotated bit-interleaved format across `absorb` and `squeeze`, calling `KeccakF1600_StatePermute_ir` directly. Only the 17 rate lanes are converted via `keccak_absorb_lanes_ir` and `keccak_squeeze_lanes_ir` using an 18-instruction `pkhbt`/`pkhtb` + 4× `swapmove` sequence. The standard `KeccakF1600_StatePermute` wrapper is kept for direct unit tests.

\newpage

### 2.3 Results

| Implementation | `KeccakF1600` (avg 2048) | vs C | `SHAKE256` (1 KiB) | `.S.o` Size | Stack (Perm / XOF) |
|---|---:|---:|---:|---:|---:|
| C reference | 19,714 cyc. | 1.00× | — | — | — |
| Initial ASM | 18,092 cyc. | 1.09× | 278,818 cyc. | 2,332 B | 296 B / 912 B |
| **Optimized ASM** | **13,061 cyc.** (−27.8%) | **1.51×** | **181,905 cyc.** (−34.8%) | **2,420 B** | **308 B / 820 B** |

Inside the persistent sponge (`SHAKE256`), the effective permutation cost drops to **~11,250 cycles**.

## 3. Part B — ML-DSA-65

### 3.1 Assembly Polynomial Core (`ntt_asm.S`, `poly_asm.S`)

Arithmetic operates in $R_q = \mathbb{Z}_q[X]/(X^{256}+1)$ with $q = 8{,}380{,}417$ ($Q^{-1} \bmod 2^{32} = 58{,}728{,}449$). Four core polynomial routines were implemented in assembly:

- **`ntt` & `invntt_tomont` (`ntt_asm.S`, 3,960 B)**: Merged **3+3+2** (forward) and **2+3+3** (inverse) butterfly layers keep 8 coefficients in registers across 3 stages, cutting memory traffic by 3×, with signed 3-instruction Montgomery reduction (`smull`, `mul`, `smlal`).
- **`poly_pointwise_montgomery` (`poly_asm.S`)**: 4-coefficient burst (`ldmia`/`ldrd`/`stmia`) with zero FPU spills and zero extra register moves (`RdHi == Rn` on `smull`/`smlal`), in-place safe for `c == a` or `c == b`, improving from 2,640 to **2,188 cycles** (**2.37×** vs C).
- **`poly_pointwise_acc_montgomery` & `poly_reduce` (`poly_asm.S`)**: In-place Montgomery MAC and 4-way Barrett-like reduction via `add`, `asr #23`, and `mls` (**1,667 cycles / 2.49×** vs C).

### 3.2 Stack Reduction: Matrix Streaming & 1-Pass Signing

The reference code allocates the full $K \times L$ matrix `mat[6][5]` (30 KiB) together with `s1`, `s2`, `t0`, `y`, `z`, `w0`, `w1`, and `h` simultaneously on the stack (**61,112 / 79,784 / 57,920 B** — nearly 2.5× over the 32 KiB limit). I redesigned `sign.c` and `poly.c` in two stages:

1. **2-Polynomial Coefficient Streaming (< 4 KiB everywhere)**:
   - **Zero-buffer $A$ streaming**: `poly_uniform_pointwise_acc_montgomery` streams each entry $A_{i,j}$ directly from SHAKE128, multiplying accepted coefficients by $\hat{v}_j$ and accumulating into `acc` on the fly so only **two live polynomials** (`ws.p0`, `ws.p1` = 2 KiB) exist on the stack.
   - **Zero-copy pointers & unions**: `&rho`, `&key`, `&tr` point directly into `pk`/`sk`; disjoint temporary buffers (`buf42`, `mu`, `w1_row`, `c2` in `verify`) share a single `union`.
   - **Zero-stack `y` cache in `sig_z`**: In `sign`, `sig + CTILDEBYTES` (3,200 B of the caller's output buffer) stores packed `y[0..4]` once during Phase 1, avoiding 60 redundant `poly_uniform_gamma1` calls (**300 Keccak permutations saved per attempt**) at **0 B** stack cost.
   - **Compact 57 B sparse challenge $c$ in `verify`**: Since $c$ has only $\tau = 49$ nonzeros in $\{-1,+1\}$, `verify` stores 49 positions plus a 64-bit sign mask (57 B vs 1,024 B) and computes $Az - c \cdot 2^d t_1$ directly without NTTing $c$ or $t_1$.
   - Result: **2,788 / 3,904 / 3,212 B** peak stack (**−95%** vs baseline).

2. **1-Pass `sign` via 19-Bit Packed `w0`**:
   - The 2-pass `< 4 KiB` design recomputed $w = A \cdot y$ in Phase 3 whenever $z$ passed its norm check.
   - Because ML-DSA-65 low bits satisfy $w_0 \in [-\gamma_2, \gamma_2]$ ($\gamma_2 = 261{,}888$), shifting to $u = \gamma_2 - w_0 \in [0, 523{,}776] < 2^{19}$ enables lossless **19-bit packing** (`pack_w0_oct`: 8 coefficients → 19 bytes, 608 B/poly, **3,648 B** for all 6 rows) alongside packed `w1_all` (**768 B**).
   - Keeping `w0_all` and `w1_all` eliminates the second $A \cdot y$ pass, removes the extra `state_c` sponge (−204 B), reuses a single $\hat{c} = \text{NTT}(c)$ across Phases 2 and 3, and packs `z` directly in-place into `sig_z`.
   - **Stack–Speed Trade-Off**: Because minimizing stack usage is the primary ML-DSA criterion, both Pareto points are archived in `benchmarks/HISTORY.md`. Stage 2 (`2ec68f1`) enforces a strict **< 4 KiB** ceiling everywhere (**3,012 / 3,884 / 3,208 B**); the final 1-pass build (`df301d2`) keeps `keypair` and `verify` unchanged at ~3 KiB and invests **+3,732 B** solely in `sign` (to **7,616 B**, **−90.5%** vs. baseline, 4.3× below 32 KiB) to save **5.02M cycles** (**−23.4%**, **~1.38M cycles/KiB**; see Section 5.2).

### 3.3 Streaming Pipeline Acceleration

Once $A$ is streamed, SHAKE128 and rejection sampling dominate runtime (>70%). Three optimizations accelerated the streaming path:

1. **24 MHz FPU-Register Keccak + Persistent IR Sponge**: Unlike Part A (168 MHz, fetch-bound), `ml-dsa` runs at 24 MHz (0 Flash wait states, instruction-bound). Holding `D[0..9]` in `s5..s14` and `Ce[0..4]` in `s0..s4` replaces 70 SRAM accesses/round with 1-cycle `vmov`s and reduces Keccak stack by 60 B (to **248 B**). Extending `fips202.c` (`keccak_xor_lane_ir`, `keccak_squeeze_lane_ir`) keeps **100% of ML-DSA sponges in persistent IR**.
2. **ASM Fused Rejection Sampler + Montgomery MAC (`poly_asm.S`)**: Four block kernels (`rej_uniform_set/acc_block_fast/tail_asm`) load 3 words (12 B = 4 candidates) per `ldmia`, extract 4 × 23-bit candidates with `ubfx`/`bfc`, and immediately accumulate `montgomery_reduce(t * v[ctr])`. Since each 168-byte SHAKE128 block produces at most $168/3 = 56$ coefficients, the first **4 blocks** ($4 \times 56 = 224 < 256$) skip all `ctr < N` bound checks.
3. **ASM Sparse Challenge Multiply (`poly_sub_sparse_mul_asm`)**: Used exclusively in `verify` on public $c$, unrolling the negacyclic add/sub loops 4-way (`ldmia`/`ldrd`/`stmia`).

\needspace{20\baselineskip}

### 3.4 Results

To remove rejection-sampling variance across runs, `sign` is reported as a fixed-seed 10-signature average (`det ×10`; see Section 6).

| Stage | `keypair` cyc. | `sign` (det ×10) | `verify` cyc. | Stack (B, `kp/sign/ver`) | `.text` |
|---|---:|---:|---:|---:|---:|
| Baseline (ASM core) | 4,026,876 | — | 3,827,981 | 61,112 / 79,784 / 57,920 | 17,280 B |
| + 2-poly streaming | 3,363,113 (−16.5%) | 25,163,906 | 3,928,774 (+2.6%) | 2,788 / 3,904 / 3,212 | 19,712 B |
| + IR sponge & ASM stream | 2,822,101 (−29.9%) | 21,420,305 (−14.9%) | 3,215,071 (−16.0%) | 3,012 / 3,884 / 3,208 | 22,580 B |
| **+ 1-pass `sign` (19-bit `w0`)** | **2,821,517 (−29.9%)** | **16,401,112 (−34.8%)** | **3,218,118 (−15.9%)** | **3,012 / 7,616 / 3,208** | **23,412 B** |

*ASM vs C polynomial microbenchmarks:*

| Function | C Reference | Assembly | Speedup |
|---|---:|---:|---:|
| `ntt` | 32,906 cyc. | **9,111 cyc.** | **3.61×** |
| `invntt_tomont` | 42,210 cyc. | **9,600 cyc.** | **4.40×** |
| `poly_pointwise_montgomery` | 5,190 cyc. | **2,188 cyc.** | **2.37×** |
| `poly_reduce` | 4,158 cyc. | **1,667 cyc.** | **2.49×** |

Total ML-DSA implementation `.text` (excluding `test.c.o`) is **23,412\ B**.

\newpage

## 4. Evolution Since the Oral Presentation

At the time of the oral presentation, Part A consisted of the initial bit-interleaved `KeccakF1600` baseline (18,092 cycles) and Part B consisted of the 4 core polynomial ASM routines on top of the unstreamed reference stack (57,920–79,784 B). All subsequent optimizations were implemented afterward, adapting and combining techniques presented by classmates alongside my own integration work.

### 4.1 New Operations & Sources

| Part | New Operation / Optimization | Source |
|---------|--------------------------------------------------------------|--------------------------------------|
| **Part A** | Half-plane processing & lazy rotation (`48 → 0` `ror`s/round) | Chieh-Hsiu Teng, Hsin-Yu Lin, Shau-Jiun Lan, \cjk{郭騏熏} |
| **Part A** | 168 MHz 16-bit loop tuning (`.Lround` = 1,198 B, 0 FPU) | Chieh-Hsiu Teng, Hsin-Yu Lin |
| **Part A** | Early Parity (fused $\theta_c$ in $\chi$) & persistent IR sponge (`*_ir`) | Filippo Contiero, Chieh-Hsiu Teng |
| **Part A** | 18-instruction `pkhbt`/`pkhtb` + `swapmove` lane interleaving | Shau-Jiun Lan |
| **Part B** | 2-poly $A$ streaming (`poly_uniform_pointwise_acc_montgomery`) | Chieh-Hsiu Teng, \cjk{陳威仲} |
| **Part B** | Zero-copy `&rho`/`&key`/`&tr`, `union` & `sig_z` `y`-cache | \cjk{謝冠宇}, Henry Wu, Chieh-Hsiu Teng |
| **Part B** | 1-pass `sign` via 19-bit packed `w0_all` (`pack_w0_oct`) | \cjk{陳威仲} |
| **Part B** | 192 B branchless hint bitmap & full-row norm/hint checks | Chieh-Hsiu Teng, Henry Wu |
| **Part B** | 24 MHz FPU Keccak (`D`, `Ce` in `s0..s14`) & IR `fips202.c` | Hsin-Yu Lin |
| **Part B** | ASM fused `rej_uniform_*_asm` + MontMAC (3w→4c, 4-block skip) | Chi Wang |
| **Part B** | 57 B sparse $c$ & ASM `poly_sub_sparse_mul_asm` (`verify`) | \cjk{牟立元}, Chieh-Hsiu Teng |
| **Part B** | Zero-spill `poly_pointwise_montgomery` (2,640 → 2,188 cyc.) | Chieh-Hsiu Teng, Henry Wu |
| **Part B** | Fixed-seed 10-signature `sign` benchmark (`test.c`) | \cjk{牟立元} |

\needspace{12\baselineskip}

### 4.2 Presentation vs. Final Results

| Metric | Presentation | Final | Change |
|----------------------------------------|-----------------------:|-----------------------:|------------------------:|
| **Part A** — `KeccakF1600` (avg 2048) | 18,092 cyc. (1.09×) | **13,061 cyc.** (**1.51×**) | **−27.8%** |
| **Part A** — `SHAKE256` (1 KiB) | 278,818 cyc. | **181,905 cyc.** | **−34.8%** |
| **Part A** — `keccakf1600.S.o` `.text` | 2,332 B | **2,420 B** | +88 B |
| **Part B** — `poly_pointwise` (ASM) | 2,640 cyc. (1.97×) | **2,188 cyc.** (**2.37×**) | **−17.1%** |
| **Part B** — `keypair` | 4,026,876 cyc. | **2,821,517 cyc.** | **−29.9%** |
| **Part B** — `verify` | 3,827,981 cyc. | **3,218,118 cyc.** | **−15.9%** |
| **Part B** — `sign` (det ×10) | — (25.16M at 2-pass) | **16,401,112 cyc.** | **−34.8%** vs 2-pass |
| **Part B** — Stack (`kp/sign/ver`, B) | 61,112 / 79,784 / 57,920 | **3,012 / 7,616 / 3,208** | **−95.1 / −90.5 / −94.5%** |
| **Part B** — Impl `.text` | 17,280 B | **23,412 B** | +6,132 B |

\needspace{14\baselineskip}

## 5. Comparison with the State of the Art

### 5.1 Keccak-$f$[1600] (Part A)

| Implementation | Clock / WS | Unrolling | `KeccakF1600` cyc. | Code Size |
|----------------------------------------|-------------------:|----------------:|-----------------------:|------------------:|
| **This work (`shake256`)** | 168 MHz (5 WS) | 1× rolled | **13,061** | **2,420 B** |
| XKCP (ARMv7-M in-place) | 24 MHz (0 WS) | 4× unrolled | 12,969 | ~5.5 KiB |
| Adomnicăi bal. (`pqm4`) [Ado23] | 24 MHz (0 WS) | 4× unrolled | ~9,440 | ~5.5 KiB (core) |
| Adomnicăi fast [Ado23] | 24 MHz (0 WS) | 4× unrolled | 9,242 | ~8.5 KiB (core) |
| Huang et al. [HAZ+24] | 24 MHz (0 WS) | 4× unrolled | 9,218 | > 4 KiB |

Published state-of-the-art ARMv7-M Keccak implementations [Ado23, HAZ+24] reach **9.2k–9.4k cycles** at 24 MHz (0 Flash wait states) by unrolling 4 rounds in place, which exceeds both the **no-unrolling** rule and the **4 KiB** code-size limit. By contrast, my single-round rolled implementation fits in **2,420 B** (`.Lround` = 1,198 B) and achieves **13,061 cycles** (~11,250 inside the persistent sponge) even under 5 Flash wait states at 168 MHz — matching XKCP's 0-WS cycle count while cutting code size by more than 2× and minimizing ART cache misses at full clock speed.

\needspace{12\baselineskip}

### 5.2 ML-DSA-65 (Part B)

Official `pqm4` entries reflect `benchmarks.md` averages (1,000 runs, Cortex-M4 at 0 WS) for FIPS 204 `ml-dsa-65`; [AHKS22, HAZ+24, ZZT+24] report Round 3 Dilithium3 (same lattice dimensions) on STM32F407 at 24 MHz.

| Implementation | `keypair` | `sign` | `verify` | Stack (B, `kp/sign/ver`) | `.text` |
|------------------------------------|-----------:|------------:|-----------:|-------------------------:|-------------:|
| **This work (1-pass)** | **2,821,517** | **16,401,112** | **3,218,118** | **3,012/7,616/3,208** | **23,412 B** |
| **This work (`<4 KiB`)** | 2,822,101 | 21,420,305 | 3,215,071 | **3,012/3,884/3,208** | 22,580 B |
| `pqm4` `m4fstack` [pqm4] | 3,425,556 | 17,242,683 | 5,036,662 | 4,400/6,556/2,584 | 23,044 B |
| `pqm4` `m4f` [pqm4] | 2,516,006 | 6,193,171 | 2,415,944 | 60,824/68,872/9,888 | 19,328 B |
| Abdulrahman et al. [AHKS22] | 2,827k | 6,623k | 2,692k | 9,540/69,000/58,000 | — |
| Huang et al. [HAZ+24] | 2,394k | 5,574k | 2,302k | > 32 KiB (speed) | — |
| Zheng et al. [ZZT+24] | 2,367k | 5,866k | 2,311k | 9,548/68,108/9,844 | — |

- **Against low-stack state of the art (`pqm4 m4fstack`)**: At virtually identical `.text` size (23,412 B vs. 23,044 B), my 1-pass build is **17.6% faster on `keypair`** with **31.5% lower stack**, **36.1% faster on `verify`**, and **4.9% faster on `sign`** (10-seed det. avg vs. `pqm4`'s 1,000-run avg). My Stage 2 `< 4 KiB` build further cuts `sign` stack **40.8% below `m4fstack`** (3,884 B vs. 6,556 B) while staying faster on `keypair` and `verify`.
- **Against high-RAM speed builds (`pqm4 m4f`, [AHKS22, HAZ+24, ZZT+24])**: Speed-optimized builds reach 2.4–2.5M cycles on `keypair`/`verify` and 5.6–6.6M cycles on `sign` by allocating 60–69 KiB of stack (> 2× over the 32 KiB limit) to cache full vectors/matrices, alongside 4-round unrolled Keccak and 16-bit Plantard small-modulus NTTs or sparse `sign` multiplication for $c s_1, c s_2, c t_0$. Even under strict low-stack streaming, my `keypair` matches [AHKS22] and stays within **12.1% of `pqm4 m4f`** at **20× smaller stack**.

## 6. Added Tests & Reproducible Benchmarking

Beyond the provided NIST KATs, functional tests, and `./run-all-tests.sh` (all passing on QEMU and hardware):

- **SHAKE256 Differential & Calibrated Speed (`shake256/test.c`)**: `run_differential` checks bit-exact equality between assembly and C `KeccakF1600` over 25 Xorshift32-generated 1600-bit states; `run_speed_compare` times 2,048 calls of both with an empty-loop calibration.
- **ML-DSA Differential, Microbenchmarks & Deterministic Sign (`ml-dsa/test.c`)**:
  - `test_asm_differential` runs 16 randomized trials across 256 coefficients: `ntt` and `invntt_tomont` over $(-q, q)$, `poly_pointwise_montgomery` over $(-9q, 9q) \times (-q, q)$ including **in-place (`c == a`)**, `poly_pointwise_acc_montgomery` over $(-4q, 4q)$, and `poly_reduce` over $\pm 2.1 \times 10^9$.
  - `run_asm_speed_compare` benchmarks C vs. ASM for the 4 core polynomial routines, while `run_deterministic_sign_bench` averages 10 fixed-seed signatures to remove rejection-sampling variance.
- **Benchmark Archiving (`benchmarks/record.py`)**: Captures UART logs and `.text`/`.bss` sizes into `benchmarks/runs/` and `benchmarks/HISTORY.md` for reproducible stage-by-stage tracking.

## 7. Constant-Time Security Analysis

All secret-processing paths were audited at both the C and disassembled binary levels:

- **Keccak-$f$[1600] & Polynomial ASM (`keccakf1600.S`, `ntt_asm.S`, `poly_asm.S`)**: Disassembly confirms only unconditional calls and fixed loop-counter branches (24 rounds, 25 lanes, public `nlanes` rate, fixed 256-coeff loops). Rotations and twiddle accesses use public indices only.
- **Signing Flow (`sign.c`)**: Norm failures are OR-accumulated across all $L = 5$ rows of $z$, all $K = 6$ rows of $w_0 - c s_2$, and all $K = 6$ rows of $c t_0$ and hints (no early row exit). Hints accumulate branchlessly in `ws.u.h_bits` (192 B); encoding into `sig_h` runs only after acceptance when `sig` is public.
- **Public-Only Paths**: `rej_uniform_*_asm` operates exclusively on the public matrix $A$ ($\rho \in \text{pk}$); `poly_sub_sparse_mul_asm` runs only in `verify` on public $c \in \text{sig}$, while `sign` uses NTT.

\needspace{10\baselineskip}

## 8. Use of AI Tools

AI coding assistants served as an engineering aid under continuous manual review and hardware testing:

- **Search & Code-Generation Scripts**: Writing offline Python scripts to search the $2^{20}$ fixed-point lazy-rotation space for Keccak-$f$[1600] and generate verified assembly schedules and round-constant tables.
- **Optimization, Debugging & Drafting**: Exploring trade-offs (168 MHz code density vs. 24 MHz FPU usage, 19-bit `w0` packing), diagnosing assembly bugs (a round-constant typo via QEMU GDB, an `smlal` register hazard), and polishing report/slide formatting.
- **Comprehension & Verification**: Every generated snippet was studied, audited manually at the C and disassembly levels (register allocation, stack bounds, and timing safety), and accepted only after passing the full test and benchmark suite (Section 6).

## 9. Conclusion

Both implementations meet all project objectives and deliver strong gains over the baselines:

- **Part A (`shake256`)** reaches **13,061 cycles** on `KeccakF1600` (**1.51×** vs. C) and **181,905 cycles** on `SHAKE256` (**−34.8%**) in **2,420 B**, illustrating how 16-bit code density governs throughput under 168 MHz Flash wait states.
- **Part B (`ml-dsa`)** cuts peak stack by **90.5–95.1%** (**3,012 / 7,616 / 3,208 B**) while accelerating `keypair` (**2.82M**, **−29.9%**), `verify` (**3.22M**, **−15.9%**), and 1-pass `sign` (**16.40M**, **−34.8%** vs. 2-pass) — outperforming `pqm4 m4fstack` in speed across all three operations while preserving a verified `< 4 KiB` alternative in history.

## References

\small

- **[pqm4]** M. J. Kannwischer et al., *pqm4: Testing and Benchmarking NIST PQC on ARM Cortex-M4*, `github.com/mupq/pqm4`.
- **[Ado23]** A. Adomnicăi, *An Update on Keccak Performance on ARMv7-M*, IACR ePrint 2023/773, 2023.
- **[AHKS22]** A. Abdulrahman et al., *Faster Kyber and Dilithium on the Cortex-M4*, ACNS 2022.
- **[HAZ+24]** J. Huang et al., *Revisiting Keccak and Dilithium Implementations on ARMv7-M*, IACR TCHES 2024(2), pp. 1–24.
- **[ZZT+24]** J. Zheng et al., *ESPM-D: Efficient Sparse Polynomial Multiplication for Dilithium on ARM Cortex-M4 and Apple M2*, 2024.
