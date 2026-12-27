# Synthèse des meilleures idées d'optimisation (Slides de la promotion CE2026)

Analyse des présentations des **8 décembre 2026** (`presentations-2026-12-08.pdf`) et **15 décembre 2026** (`presentations-2026-12-15.pdf`) afin de planifier nos prochaines optimisations sur **Part A (SHAKE256)** et **Part B (ML-DSA-65)**, avec attribution exacte de chaque idée.

---

## 1. Positionnement actuel (Baseline `01-m1-asm-core`)

| Métrique (STM32F407) | Notre baseline actuelle | Meilleurs résultats de la promo | Écart / Opportunité |
|---|---:|---:|---|
| **Part A — `KeccakF1600`** | **18 092 cyc.** (168 MHz) | **12 007 cyc.** @ 168 MHz (鄧杰修) / **9 339–9 810 cyc.** @ 24 MHz (藍少君, F. Contiero) | **−30 % à −45 %** possibles sous 4 KiB |
| **Part A — `SHAKE256` (1 KiB)** | **278 818 cyc.** | **148 761–194 749 cyc.** (楊珽盛, F. Contiero, 林信佑) | **−35 % à −45 %** possibles |
| **Part B — `ntt` / `invntt`** | **9 111 / 9 600 cyc.** | **8 055 / 8 888 cyc.** (王淇), **8 932 / 9 013 cyc.** (烏唯衡) | Déjà très solide ; marge de ~10 % |
| **Part B — `poly_pointwise`** | **2 640 cyc.** | **2 189 cyc.** (鄧杰修), **3,52×** (烏唯衡) | −15 % à −20 % possibles |
| **Part B — Stack ML-DSA-65** (`kp / sign / ver`) | **61,1 / 79,8 / 57,9 KiB** | **2,8 / 4,2 / 2,7 KiB** (鄧杰修), **3,1 / 7,0 / 3,3 KiB** (陳威仲), **4,1 / 5,7 / 5,4 KiB** (王淇) | Priorité n°1 (limite : 32 KiB ; cible : **< 4 KiB**) |

---

## 2. Partie A — SHAKE256 : 2 idées majeures à implémenter

Dans notre `keccakf1600.S` actuel (18 092 cycles, 2 332 B), les 3 causes principales de lenteur sont :
1. **~48 instructions `ror` explicites par tour** ($\times 24 = 1\,152$ cycles) au lieu d'exploiter le *barrel shifter* gratuit de Cortex-M4.
2. **Spills répétés sur la pile** (`D[0..4]` relu 100 fois via `ldr lr, [sp, #2xx]` car on traite `E` et `O` en même temps) + **relecture des 50 mots à chaque début de tour** pour $\theta$.
3. **Entrelacement / désentrelacement des 25 lanes à chaque appel** de `KeccakF1600_StatePermute` (~1 800 cycles perdus par permutation).

### Idée A1 — Lazy Rotation (barrel shifter) + Half-Plane Processing + `D` dans les registres FPU

- **Présentations sources** :
  - **郭騏熏 (`b13902076`)** — `presentations-2026-12-08.pdf`, slides p. 4–9 (*Lazy Rotation* : 19 700 → **13 100 cycles**, 1,5×).
  - **鄧杰修 (`r15631009`)** — `presentations-2026-12-08.pdf`, slides p. 70–71 (*Lazy Rotation à offsets fixes* : 47 → **0 `ror` explicites/tour**, **12 007 cycles** @ 168 MHz en **1 576 B**, plus rapide qu'Adomnicăi à 168 MHz car la boucle tient dans le cache ART 1 KiB).
  - **林信佑 / Hsin-Yu Lin (`m11415201`)** — `presentations-2026-12-15.pdf`, slides p. 109–113 (*Fixed-point lazy rotation* à 0 `ror` + stockage de `D` dans les registres FPU : **12 345 cycles** @ 168 MHz, 1 268 B de boucle).
  - **藍少君 / Shau-Jiun Lan (`b12902010`)** — `presentations-2026-12-15.pdf`, slides p. 164–168 (*Round-Invariant Lazy Rotation* + *Half-Plane Processing* : **9 339 cycles** @ 24 MHz, bat `pqm4`).
  - **楊珽盛 (`r14k41045`)** — `presentations-2026-12-15.pdf`, slides p. 192–193 (*Lazy rotation* 48 → 3 `ror` + *Half-plane processing* : 82 % du gain total sur SHAKE256).
  - **Maximilian Meier** — `presentations-2026-12-15.pdf`, slides p. 245–246 (*Lazy rotations* + *Plane by plane* : **13 355 cycles**).
  - **吳松頤** — `presentations-2026-12-15.pdf`, slide p. 63 (*`D` dans les registres FPU* : 16 262 → 15 542 cycles).

- **Principe technique** :
  1. **Half-Plane Processing** : en bit-interleaved, les mots pairs (`E`) et impairs (`O`) d'une ligne de sortie dans $\chi$ sont totalement indépendants ! En traitant **5 mots pairs puis 5 mots impairs** (au lieu de 10 mots à la fois), la pression sur les registres chute drastiquement : on peut grouper les loads (`ldr`/`ldmia`) avant les opérations ALU et stocker les 10 mots de `D[0..4]` dans les registres FPU caller-saved **`s0..s9`** (`vmov` = 1 cycle, **0 accès pile**).
  2. **Lazy Rotation** : au lieu d'écrire des `ror` séparés pour $\rho$, on laisse chaque lane en mémoire avec une « dette de rotation » fixe et on absorbe la différence de rotation **gratuitement** dans le *barrel shifter* des instructions suivantes :
     ```asm
     /* Au lieu de : ror a; ror b; ror c; bic t, b, c; eor out, t, a (5 cycles) */
     bic  t, b, c, ror #(r - q)     /* 1 cycle */
     eor  out, t, a, ror #(p - q)   /* 1 cycle */
     ```
     Avec un **point fixe de dettes de rotation** (林信佑 p. 112–113, 藍少君 p. 166–167) — générable et vérifiable par un script Python — le nombre de `ror` explicites passe de **48 à 0–4 par tour** tout en gardant **un seul corps de boucle** ($\le 4\,\text{KiB}$).
  - **Attention horloge 168 MHz** (林信佑 p. 110, 鄧杰修 p. 71) : à 168 MHz (5 wait states Flash, cache ART 1 KiB), garder la boucle compacte (avec des instructions 16 bits quand possible) évite les défauts de cache Flash et rend la boucle roulée plus rapide qu'une boucle déroulée de 6 KiB.

- **Gain attendu** : `KeccakF1600` : **18 092 → ~12 000–13 000 cycles** (code size ~1,6–2,5 KiB $\le$ 4 KiB).

---

### Idée A2 — Early Parity (fusion $\theta_c$ dans $\chi$) + Éponge persistante en format bit-interleaved

- **Présentations sources** :
  - **Filippo Contiero (`r15942161`)** — `presentations-2026-12-15.pdf`, slides p. 224–232 :
    - *Bit-interleaved sponge* (conversion uniquement dans `absorb`/`squeeze`) : 16,5k → **12,6k cycles**.
    - *Fused $\theta_c - \chi$ (Early Parity)* : accumule `C_e`/`C_o` du tour suivant dans `r2..r6` pendant $\chi$, éliminant **$23 \times 50 = 1\,150$ `ldr`** → **9 810 cycles** (`163 357` sur SHAKE256, 3 144 B, 244 B stack).
  - **郭騏熏 (`b13902076`)** — `presentations-2026-12-08.pdf`, slide p. 8 (*Early Parity*).
  - **Quenton Robledo Edgar (`t15902105`)** — `presentations-2026-12-08.pdf`, slides p. 183–184 (*Next-round $\theta$ parity in $\chi$* + conversion déplacée dans `load64`/`store64` : **13 191 cycles**, 1 800 B).
  - **鄧杰修 (`r15631009`)** — `presentations-2026-12-08.pdf`, slide p. 69 (*Sponge state stays interleaved*, seules les 17 lanes du rate sont converties).
  - **牟立元 (`b13902116`)** — `presentations-2026-12-15.pdf`, slide p. 135 (*$\chi$ produces next round's column parities for free* + *interleaved sponge*).
  - **藍少君 (`b12902010`)** — `presentations-2026-12-15.pdf`, slides p. 169–173 (*Optimized bit interleaving* : **34 → 18 instructions/lane** via `pkhbt`/`pkhtb` + 4 `swapmove`, économisant **1 134 cycles** par appel, + *Direct absorb/squeeze on IR*).

- **Principe technique** :
  1. **Early Parity (fusion $\theta_c$ dans $\chi$)** : dès qu'une lane de sortie est produite par $\chi$ (et $\iota$ pour la lane 0), elle est déjà dans un registre — on la XORe immédiatement dans l'accumulateur de parité `C[x]` du tour suivant ! Au début des tours 1 à 23, `C[0..4]` est déjà prêt : on économise **1 150 chargements mémoire** par permutation.
  2. **Éponge bit-interleaved (`shake256.c` & `ml-dsa/fips202.c`)** : au lieu d'entrelacer/désentrelacer les **25 lanes** à chaque appel de `KeccakF1600_StatePermute`, on garde `state[25]` en format `(E, O)` pendant toute la durée de vie de l'éponge, et on ne convertit que les octets entrants/sortants (`absorb`/`squeeze`, soit au plus 17 lanes pour SHAKE256 ou 21 lanes pour SHAKE128) à l'aide de la routine 18-instructions (`pkhbt`/`pkhtb` + `swapmove`, **藍少君 p. 171**).
  - *Note compatibilité* : on conserve un wrapper `KeccakF1600_StatePermute` (qui convertit entrée/sortie pour le test unitaire direct) et une fonction interne `KeccakF1600_StatePermute_interleaved` appelée par `shake256.c` et `ml-dsa/fips202.c` !

- **Gain attendu** :
  - **Part A** : `SHAKE256` (1 KiB) : **278 818 → ~165 000–185 000 cycles** (−35 % à −40 %).
  - **Part B** : accélération directe de `keypair`, `sign` et `verify` (où SHAKE représente plus de la moitié des cycles après streaming de $A$).

---

## 3. Partie B — ML-DSA-65 : meilleures idées (au-delà du streaming de $A$)

Nous avons déjà le streaming de la matrice $A$ prévu dans le Milestone 2 (`pdf-docs/ml-dsa-milestone2-streaming.patch`). Voici les **4 meilleures idées complémentaires** relevées chez les camarades ayant fait ML-DSA :

### Idée B1 — Coefficient streaming de $A$ (0 KiB de buffer) + Buffers compacts (`w0` 19–20 bits, `h` 192 B, zéro-copie `sk`/`pk`/`sig`)

- **Présentations sources** :
  - **陳威仲 (`r14943006`)** — `presentations-2026-12-15.pdf`, slides p. 32–35 :
    - *Coefficient streaming* : chaque coefficient $a_{i,j,k}$ sorti par SHAKE128 est immédiatement multiplié par $y_j[k]$ et accumulé dans $t_i[k]$ $\Rightarrow$ **0 KiB de buffer pour $A$** (on économise même le polynôme temporaire de 1 KiB !).
    - *Compact storage* : `w1` réduit à un **bitmap non-nul de 1 bit** (6 144 B → **192 B**), `w0` packé sur **19 bits** (6 144 B → **3 648 B**).
  - **鄧杰修 (`r15631009`)** — `presentations-2026-12-08.pdf`, slides p. 72–73 & 77 (**meilleure stack de la promo** : `keypair` **2 816 B**, `sign` **4 176 B**, `verify` **2 720 B**, 36–37 % sous `pqm4 m4fstack` !) :
    - *Stream A fused with pointwise multiply*, recalcul de $w$ en 2 passes dans `sign`, `sig` réutilisé comme espace de travail, hints en bitmap **192 B**, et dans `verify` accumulateur packé **23 bits (736 B)**.
  - **謝冠宇 (`b13902070`)** — `presentations-2026-12-08.pdf`, slides p. 213–218 :
    - *Pointeurs zéro-copie* (`&ρ`, `&K`, `&tr` pointant directement dans `sk`/`pk`, −128 B gratuits), partage de buffers morts (`union`), pack/unpack 1 polynôme à la fois.
  - **烏唯衡 / Henry Wu** — `presentations-2026-12-08.pdf`, slides p. 196–198 :
    - Emprunt des buffers `pk`/`sk`/`sig` comme espace temporaire (`4 892 / 6 036 / 6 076 B`).

- **Ce que ça nous apporte en plus de notre Milestone 2** :
  - Appliquer notre patch Milestone 2 (qui vise déjà ~2,8 / ~3,8 / ~3,2 KiB), puis y ajouter le **coefficient streaming de $A$** (qui supprime un polynôme live ou un buffer dans `poly_uniform` + fusionne sampling et `MontMul`), les **pointeurs zéro-copie `&ρ, &K, &tr`** dans `sk`/`pk`, et l'accumulateur 23 bits dans `verify` pour viser **< 2,8 KiB** sur `verify` aussi !

---

### Idée B2 — Multiplication éparse du challenge $c$ (`57 B`) sans NTT, aussi dans `sign` (et en assembleur)

- **Présentations sources** :
  - **牟立元 (`b13902116`)** — `presentations-2026-12-15.pdf`, slides p. 139 & 146 :
    - $c$ ne contient que $\tau = 49$ coefficients $\pm 1$ $\implies$ représentable en **57 octets** (au lieu de 1 KiB).
    - Calcule $c \cdot s_1$, $c \cdot s_2$ et $c \cdot t_0$ directement par 49 additions/soustractions décalées sur des secrets dépackés à la volée, **sans jamais passer $c, s_1, s_2, t_0$ par la NTT** (−35,8 KiB dans `sign` !).
    - Propose `poly_sparse_mul` en assembleur (sans branchement) pour accélérer chaque itération de `sign`.
  - **鄧杰修 (`r15631009`)** — `presentations-2026-12-08.pdf`, slide p. 72 :
    - Utilise `c · t1` épars dans `verify` (49 additions décalées, zéro NTT sur $c$ ni $t_1$).
  - **王淇 / Chi Wang (`b12902057`)** — `presentations-2026-12-08.pdf`, slide p. 65 (référence `[ZZT+24]` ESPM-D).

- **Nuance sécurité (Constant-Time) à respecter** :
  - Dans **`verify`**, $c$ est **public** : la multiplication éparse par liste d'indices est **100 % sûre** et fait gagner à la fois stack et cycles.
  - Dans **`sign`**, le challenge $c$ d'une tentative **rejetée** n'est pas publié — mais les 49 positions non nulles de $c$ dérivent de $w_1$ (masqué par $y$ aléatoire). Pour rester irréprochable en constant-time dans `sign`, on peut comparer les deux options (multiplication éparse vs NTT déjà ultra-rapide à 9 111 cycles) et garder l'implémentation la plus sûre/rapide.

---

### Idée B3 — Échantillonneur uniforme rapide `rej_uniform` (batch 3 mots $\to$ 4 coeffs + skip borne sur les 4 premiers blocs)

- **Présentations sources** :
  - **王淇 / Chi Wang (`b12902057`)** — `presentations-2026-12-08.pdf`, slides p. 59 & 61 :
    - *Observation mathématique* : chaque bloc SHAKE128 produit au maximum $168 / 3 = 56$ coefficients. Donc les **4 premiers blocs** produisent au maximum $4 \times 56 = 224 < 256$ coefficients $\implies$ **aucun test de débordement (`ctr < N`) nécessaire** dans la boucle des 4 premiers blocs !
    - *Batch 3 mots (12 octets) → 4 coefficients 23 bits* par opérations bit-à-bit sur registres 32 bits (au lieu de charger octet par octet avec `ldrb`).
    - Résultat : `KeyGen` **2,81M cycles** et `Verify` **2,78M cycles** (vs nos 4,03M / 3,83M !).
  - **藍少君 (`b12902010`)** — `presentations-2026-12-15.pdf`, slide p. 182 (`rej_uniform` en assembleur).

- **Pourquoi c'est stratégique pour nous** :
  - Une fois le streaming de $A$ activé, la matrice $A$ (30 polynômes) est ré-échantillonnée à chaque tentative de signature : **`rej_uniform` + SHAKE128 devient le goulot n°1** !
  - Combiner notre futur **Keccak rapide (Idées A1+A2)** + **`rej_uniform` batché 3 mots $\to$ 4 coeffs** (et fusionné avec `MontMul`) permet de compenser une grande partie du surcoût en cycles du streaming basse-stack !

---

### Idée B4 — Durcissement constant-time de l'écriture des hints dans `sig` + Benchmark déterministe multi-signatures

- **Présentations sources** :
  - **烏唯衡 / Henry Wu** — `presentations-2026-12-08.pdf`, slide p. 200 (*Hint in the reference code: a possible leak*) :
    - En plus de `make_hint`, la boucle d'écriture des hints dans `sig` (`if (h[i] != 0) hint[n++] = i;`) a une branche dépendante de `h[i]` sur les lignes 0..2 même lors d'une tentative rejetée ! Solution : écritures masquées sans branchement (+5 % sur `sign`, 0 B de stack).
  - **鄧杰修 (`r15631009`)** — `presentations-2026-12-08.pdf`, slide p. 77 (*Rejected attempts finish every hint check, no early exit*).
  - **牟立元 (`b13902116`)** — `presentations-2026-12-15.pdf`, slide p. 145 (*Benchmarks that lie*) :
    - Le benchmark `sign` fourni utilise `randombytes()` : le nombre de rejets change aléatoirement d'un run à l'autre, rendant la comparaison de cycles trompeuse ! Ajouter un **benchmark à graine fixe moyenné sur 20 signatures** dans `test.c` (sans toucher aux tests existants) donne des mesures reproductibles pour `benchmarks/HISTORY.md` et le rapport final.

- **Bonus vitesse (micro-optimisations ASM Part B)** :
  - **烏唯衡 (Dec 8, p. 199)** & **王淇 (Dec 8, p. 58)** montrent qu'il reste un léger gain possible sur `poly_pointwise_montgomery` (2 640 → ~2 100 cyc. en déroulant/pipelinant mieux) et sur `ntt` / `invntt` (~8 055–8 932 cyc. vs nos 9 111 / 9 600 cyc.).

---

## 4. Plan d'implémentation priorisé (avec archivage `benchmarks/record.py`)

| Étape | Tag benchmark | Changements | Cible attendue |
|---|---|---|---|
| **Étape 1** | `02-partA-lazy-keccak` | **Idée A1 + A2** : Half-plane + Lazy Rotation + `D` en FPU + Early Parity + éponge bit-interleaved (`shake256` & `ml-dsa/fips202.c`) | `KeccakF1600`: 18,1k → **~11–13k cyc.** ; `SHAKE256`: 279k → **~170–185k cyc.** ($\le 4\,\text{KiB}$) |
| **Étape 2** | `03-mldsa-streaming` | Réappliquer Milestone 2 (**streaming 2 polynômes**) + **Idée B1** (zéro-copie `&ρ/&K/&tr`, coeff streaming $A$) + **Idée B4** (hint CT + bench 20 signatures graine fixe) | Stack ML-DSA-65 : 79,8 KiB → **< 4 KiB** partout (`kp ~2,8 / sign ~3,8 / ver ~2,7–3,2 KiB`) |
| **Étape 3** | `04-mldsa-speed-polish` | **Idée B3** (`rej_uniform` batch 3 mots $\to$ 4 coeffs + skip borne 4 premiers blocs) + **Idée B2** (sparse `c` optimisé) + polish `poly_pointwise` | Récupérer un maximum de cycles sur `keypair`, `sign` et `verify` tout en restant **< 4 KiB** de stack |
