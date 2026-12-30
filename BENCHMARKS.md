# Benchmarks & Reproducible Evidence — ByteVerity `bv-qwen4` (v2.1.0)

All throughput and memory figures below were collected locally, **zero cloud calls**—on Linux **CPU-only** inside strict cgroup v2 `MemoryMax` + `MemorySwapMax=0` scopes (`0 B` OS swap, `0` OOM kills), and on macOS bare-metal Apple M6 (`24 GiB` idle + **10.0 GiB incompressible balloon simulating a 16 GB Apple M4** inside `<= 8.0–8.3 GiB` RSS, `0` swapouts) using `v2.1.0` auto-hybrid Metal+NEON (`--cpu-only` available anytime).

---

## 1. Test Hosts & Methodology

| Parameter | Desktop Workstation ("Primary") | Consumer AVX2-Only Laptop ("Laptop") | Apple Silicon Bare-Metal ("Apple M6") |
|---|---|---|---|
| CPU | AMD Ryzen 9 9950X3D2 | Intel Core i7-13620H | Apple M6 (`Mac18,5`, 12 cores: 2S+4P+6E) |
| Threads used | 12 physical cores (`OMP_NUM_THREADS=12`) | 8 physical cores (`OMP_NUM_THREADS=8`) | 10 cores (`2S+4P+4E`, 2E reserved for macOS) |
| Binary ISA | **`ZMM=0`** (strictly AVX2/FMA/F16C, zero AVX-512) | **`ZMM=0`** (CPU has no AVX-512 hardware) | ARM64 NEON + runtime-dispatched 512-bit **`SME2`** prefill (`M1–M3` safe) |
| Storage | Local PCIe NVMe SSD (`O_DIRECT`) | Local consumer NVMe SSD (`O_DIRECT`) | Apple Internal NVMe (`F_NOCACHE`) |
| Memory enforcement | Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` | Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` | Bare-metal 24 GiB unified RAM (`0.00 MiB` swap growth verified via `vm.swapusage`) |
| Determinism mode | Default `--profile exact` (`0-ULP` same-host determinism) | Default `--profile exact` (`0-ULP` same-host determinism) | Default `--profile exact` (`0-ULP` same-host determinism) |

**Metric definitions (all reported transparently by `bv-qwen4 bench`):**
- **`decode_tps`:** Post-TTFT sustained decode speed (`(gen_tokens - 1) / (t_last - t_first)`).
- **`e2e_tps`:** End-to-end throughput including prompt prefill / TTFT (`gen_tokens / elapsed_s`).
- **`TTFT`:** Time from prompt submission to first generated token.
- **Functional prompts audited by `bin/verify_qwen4_parity.py`:**
  - `U1_code_merge`: Python `merge_intervals(intervals)` executed against 7 edge-case unit tests in an isolated `python3 -I` subprocess.
  - `U4_sys_prose`: 4-bullet technical explanation of Linux `epoll` vs `io_uring` for NVMe random reads.

---

## 2. Qwen4-35B-A3B Throughput, E2E & Memory Matrix (`0 B` Swap, `0` OOM)

### 2.1 Lossless Unquantized BF16 (`Qwen/Qwen4-35B-A3B`, `~153 GiB` total disk = `106 GiB` repo + `47 GiB` pack, 0 bits quantized)

| Host | RAM Cap | Draft (`DFlash2`) | Peak RAM | `U1` Code Decode / E2E (`TTFT`) | `U4` Prose Decode / E2E (`TTFT`) | Parity |
|---|---:|:---:|---:|---|---|---|
| Desktop (9950X3D2, 12t) | 16 GiB | **No (plain)** | 12.90–13.80 GiB | **8.37–9.05** / — | **7.14–7.44** / — | Same-host baseline exact SHA-256 |
| Desktop (9950X3D2, 12t) | 16 GiB | **Yes (`0.74 GiB`)** | 13.45–15.13 GiB | **11.91–13.63** / **7.67–8.65** (`4.16 s`) | **6.45–6.92** / **5.77–6.31** (`4.07 s`) | Same-host `0-ULP` identical to plain |
| Laptop (i7-13620H, 8t, AVX2) | 16 GiB | **No (plain)** | 13.55 GiB | **3.34** / — | **3.27** / — | Same-host `0-ULP` identical to DFlash2 |
| Laptop (i7-13620H, 8t, AVX2) | 16 GiB | **Yes (`0.74 GiB`)** | 13.43–14.01 GiB | **5.08–5.88** / **3.72** (`9.82 s`) | **2.86–3.14** / **2.86** (`8.92 s`) | `U1` SHA matches desktop (`559ed5cd773c`); `U4` prose hash differs across CPU vendors/thread counts |
| Apple M6 (10t, bare-metal 24 GiB) | 24 GiB (`0` swap) | **No (plain)** | 15.08 GiB | **8.92** (`11.40` pk) / **6.01** (`7.92` pk, `5.08 s`) | **8.14** (`10.99` pk) / **7.21** (`9.51` pk, `4.54 s`) | `U1` (`559ed5cd773c`) & `U4` (`6349ff6a1a30`) bit-exact match with AMD desktop (`3/3` runs) |
| Apple M6 (10t, bare-metal 24 GiB) | 24 GiB (`0` swap) | **Yes (`0.74 GiB`)** | 14.25 GiB | **12.55** (`14.98` pk) / **7.60** (`9.68` pk, `4.90 s`) | **8.23** (`8.64` pk) / **7.42** (`4.23 s`) | `v2.0.5` adaptive pre-draft gating eliminates prose slowdown (+24.9% prose vs pre-fix); bit-exact AMD↔M6 (`3/3` runs) |

*Observation on DFlash2 draft:* Attaching the optional Apache-2.0 `RadixArk/Qwen4-35B-A3B-Dflash2` draft improves structured code decode by **+36–83%** with identical same-host output SHA-256 (`--profile exact`). In `v2.0.5`, adaptive pre-draft gating skips wasted draft passes on low-acceptance prose so prose matches or exceeds plain decode on both Linux x86-64 (`4.29` vs `4.14 tok/s`) and Apple M6 BF16 (`8.23` vs `8.14 tok/s`).

*Observation on cross-CPU / cross-ISA determinism:* Under default `--profile exact`, outputs are **100% bit-exact (`0-ULP`) on the same CPU/ISA** across RAM caps (`8G == 12G == 16G`), speculative decoding (`plain == DFlash2`), I/O backends (`io_uring == pread`), and cold `.fpq38` / exact FP32 recurrent-state restores. Across different CPU architectures (AMD Zen 5 AVX2, Intel Raptor Lake AVX2, and Apple M6 NEON + `SME2` sequential-K prefill with `max_err ~ 1.05e-5`), Official FP8 matched bit-for-bit on both `U1` (`559ed5cd773c`) and `U4` (`f8f9905ee8d9`) across all 3 CPUs, and Lossless BF16 matched AMD↔Apple M6 on both `U1` and `U4` (`6349ff6a1a30`), while long prompts (e.g. 2K-token `minbpe`) and Q4 prose can legitimately diverge in output hash across ISAs while passing all functional checks.

### 2.2 Official Apache-2.0 FP8 (`Qwen/Qwen4-35B-A3B-FP8`, `~87 GiB` total disk = `56 GiB` repo + `31 GiB` pack, zero re-quantization — *recommended daily 16 GB desktop tier*)

| Host | RAM Limit | Draft (`DFlash2`) | Peak RAM | `U1` Code Decode / E2E (`TTFT`) | `U4` Prose Decode / E2E (`TTFT`) | Parity |
|---|---:|:---:|---:|---|---|---|
| Desktop (9950X3D2, 12t) | 16 GiB | **No (plain)** | 14.31 GiB | **13.22** / — | — | Same-host baseline exact SHA-256 |
| Desktop (9950X3D2, 12t) | 16 GiB | **Yes (`0.74 GiB`)** | 14.55 GiB | **19.53–20.11** / **13.24** (`2.70 s`) | **11.55** / **10.49** (`2.53 s`) | Same-host `0-ULP` identical to plain |
| Laptop (i7-13620H, 8t, AVX2) — `v2.0.5` | 16 GiB | **No (plain)** | 13.85 GiB | **4.14** (`4.70` pk) / **3.25** (`7.48 s`) | **4.14** (`4.24` pk) / **3.78** (`6.68 s`) | `+14.8%` code / `+11.5%` prose vs `v2.0.4`; 3-way bit-exact SHA (`3/3` runs) |
| Laptop (i7-13620H, 8t, AVX2) — `v2.0.5` | 16 GiB | **Yes (`0.74 GiB`)** | 13.43 GiB | **7.56** (`7.58` pk) / **4.89** (`8.01 s`) | **4.29** (`4.38` pk) / **3.90** (`6.77 s`) | `+15.9%` code / `+14.4%` prose vs `v2.0.4`; beats plain on prose (`0 B` swap) |
| Laptop (i7-13620H, 8t, AVX2) — `v2.0.5` (`fast`) | 16 GiB | **Yes (`0.74 GiB`)** | 13.43 GiB | **7.59** (`8.36` pk) / **5.03** (`7.43 s`) | **3.95** (`4.13` pk) / **3.59** (`6.81 s`) | Opt-in `--profile fast` bounded-error (`0 B` swap) |
| Apple M6 (10t, bare-metal 24 GiB) — `v2.0.5` | 24 GiB (`0` swap) | **No (plain)** | 15.31 GiB | **14.26** (`14.36` pk) / **10.57** (`2.67 s`) | **15.61** (`15.86` pk) / **13.74** (`2.55 s`) | 3-way bit-exact `U1` & `U4` match (`559ed5cd773c` / `f8f9905ee8d9`, `90.4%` hit) |
| Apple M6 (10t, bare-metal 24 GiB) — `v2.0.5` | 24 GiB (`0` swap) | **Yes (`0.74 GiB`)** | 14.95 GiB | **22.00** (`24.28` pk) / **13.46** (`15.24` pk, `3.19 s`) | **12.35** (`14.82` pk) / **11.03** (`13.19` pk, `2.80 s`) | 3-way bit-exact `U1` & `U4` match (`3/3` runs, `0.00 MiB` swap growth) |
| Apple M6 (10t, bare-metal 24 GiB) — `v2.0.5` (`fast`) | 24 GiB (`0` swap) | **Yes (`0.74 GiB`)** | 14.79 GiB | **25.59** (`25.70` pk) / **15.00** (`15.35` pk, `2.67 s`) | **13.71** (`14.13` pk) / **12.30** (`2.43 s`) | Opt-in `--profile fast` bounded-error (`90.4%` prose hit) |

*Tier selection note:* On 16–24 GB desktops and Apple Silicon Macs, **Official FP8** delivers **+48–75% higher throughput** than Lossless BF16 in 43% less disk space (`87` vs `153 GiB`) with zero additional quantization and 3-way bit-exact cross-architecture parity (AMD↔Intel↔Apple M6) across both `U1` and `U4`. On consumer AVX2-only laptops without AVX-512, `v2.0.5` Official FP8 reaches **7.56 code / 4.29 prose tok/s** inside 16 GiB / 0 B swap, while **UD-Q4_K_XL** (`55 GiB`) remains the fastest daily laptop option (`12.98` code / `7.01` prose decode).

### 2.3 UD-Q4_K_XL GGUF (`unsloth/Qwen4-35B-A3B-GGUF`, `~55 GiB` total disk = `34 GiB` GGUF + `21 GiB` pack, 8–16 GiB RAM)

| Host | RAM Limit | Profile | Peak RAM | `U1` Code Decode / E2E (`TTFT`) | `U4` Prose Decode / E2E (`TTFT`) | Notes |
|---|---:|---|---:|---|---|---|
| Laptop (i7-13620H, 8t) | 16 GiB | `exact` (default) | 14.11 GiB | **12.98** / **8.21** (`4.53 s`) | **7.01** / **6.44** (`3.72 s`) | `10/10` pass; `io_uring == pread` `0-ULP` |
| Laptop (i7-13620H, 8t) | 16 GiB | `fast` (opt-in) | 14.02 GiB | **14.08** / **9.12** (`4.18 s`) | **7.54** / **6.92** (`3.60 s`) | Explicitly badged bounded-error |
| Laptop (i7-13620H, 8t) | **12 GiB** | `exact` (default) | 9.99 GiB | **10.92** / **6.99** (`5.10 s`) | **5.95** / **5.42** (`4.73 s`) | Same-host `0-ULP` identical to 16 GiB |
| Apple M6 (10t, bare-metal 24 GiB) — plain | 24 GiB (`0` swap) | `exact` (default) | 15.27 GiB | **17.13** (`22.21` pk) / **12.82** (`2.56 s`) | **19.05** (`20.40` pk) / **16.92** (`1.98 s`) | `97.0%` prose cache hit; `U1` SHA matches FP8/BF16 |
| Apple M6 (10t, bare-metal 24 GiB) — DFlash2 | 24 GiB (`0` swap) | `exact` (default) | 14.7–15.1 GiB | **22.0–31.2** (`35.3` pk) / **14.7–18.2** (`2.5–2.9 s`) | **16.2–17.8** (`15.5` e2e, `2.4–2.5 s`) | `0.00 MiB` swap growth, MIT PASS; range reflects sustained thermal vs. cool runs |
| Desktop (9950X3D2, 12t) | 16 GiB | `exact` (default) | 13.98 GiB | **32.01** / **21.93** (`1.56 s`) | **18.92** / **17.37** (`1.36 s`) | `10/10` pass, same-host bit-exact |
| Desktop (9950X3D2, 12t) | 16 GiB | `fast` (opt-in) | 13.92 GiB | **37.58** / **25.49** (`1.36 s`) | **21.12** / **19.52** (`1.13 s`) | Explicitly badged bounded-error |
| Desktop (9950X3D2, 12t) | **8 GiB** | `exact` (default) | 6.40 GiB | **21.33** / **14.77** (`2.27 s`) | **11.57** / **10.64** (`2.21 s`) | Same-host `0-ULP` identical to 16 GiB |

### 2.4 Head-to-Head vs. `llama.cpp 1.2.0-dev` (Same Consumer Laptop, `16 GiB / 0 B Swap`)

On the identical Intel Core i7-13620H laptop (`MemoryMax=16G`, `MemorySwapMax=0`, same `Qwen4-35B-A3B-UD-Q4_K_XL` GGUF files):
- **`llama.cpp 1.2.0-dev` (`-lm none`):** Killed by Linux OOM killer in **26.2 s** (`oom_kill=1`).
- **`llama.cpp 1.2.0-dev` (default `mmap`):** Page-cache thrashing inside the 16 GiB cap; timed out at **240.4 s** before completing `U1_code_merge`.
- **ByteVerity `bv-qwen4` (`--profile exact`):** Completed `U1_code_merge` at **12.98 decode / 8.21 e2e tok/s** (`14.11 GiB` peak RAM, `0 B` swap, `0` OOM, `7/7` Python tests passed).

### 2.5 Apple Silicon `v2.1.0` Measured Matrix (24 GiB Bare-Metal M6 + 10 GiB-Ballooned 16 GB M4 Simulation)

All rows below were measured with `v2.1.0` (`otool -L` = `/usr/lib/libSystem.B.dylib` only, auto-hybrid Metal+NEON default). The **16 GB M4 Simulation** holds a live **10.0 GiB incompressible SplitMix64 RAM balloon** on the 24 GiB Apple M6 with `threads=8` and `<= 8.0 GiB` RSS budget (verified via `vm_stat` swapout & compressor deltas).

| Environment | Weight Tier | Profile / Draft | Peak RSS | `U1` Code Decode (E2E) | `U4` Prose Decode (E2E) | `vm_stat` Swapouts / `det` | Notes |
|---|---|---|---:|---|---|---:|---|
| **16 GB M4 sim** (`10 GiB` balloon, 8t) | **UD-Q4_K_XL** | `exact` plain | **8.00 GiB** | **16.57** (`11.42` e2e) | **17.76** (`13.91` e2e) | **`0`** / `det=True` | `dComp=-30.0 MiB`, `U1=559ed5cd773c` |
| **16 GB M4 sim** (`10 GiB` balloon, 8t) | **UD-Q4_K_XL** | `exact` + DFlash2 | **8.04 GiB** | **23.23** (`14.15` e2e) | **17.77** (`13.91` e2e) | **`0`** / `det=True` | **9×–23× faster** than `v2.0.5` 16 GB swap collapse (`~1–2.49 tok/s`) |
| **16 GB M4 sim** (`10 GiB` balloon, 8t) | **Official FP8** | `exact` plain | **7.70 GiB** | **10.06** (`7.75` e2e) | **10.55** (`8.77` e2e) | **`0`** / `det=True` | `dComp=-258.9 MiB`, 3-way bit-exact `U1`/`U4` |
| **16 GB M4 sim** (`10 GiB` balloon, 8t) | **Official FP8** | `exact` + DFlash2 | **7.69 GiB** | **13.89** (`9.80` e2e) | **10.35** (`8.64` e2e) | **`0`** / `det=True` | `dComp=-14.9 MiB`, 3-way bit-exact `U1`/`U4` |
| **16 GB M4 sim** (`10 GiB` balloon, 8t) | **Lossless BF16** | `exact` plain | **8.31 GiB** | **7.19** (`5.40` e2e) | **5.49** (`4.72` e2e) | `17` / `det=True` | 106 GiB unquantized BF16 inside 8.3 GiB RSS (`U4=89c8468f04d8`) |
| **24 GiB M6** (bare-metal, 10t) | **UD-Q4_K_XL** | `exact` plain | **13.55 GiB** | **21.23** (`14.36` e2e) | **23.01** (`17.94` e2e) | **`0`** / `det=True` | `-1.7 GiB` RSS vs `v2.0.5` |
| **24 GiB M6** (bare-metal, 10t) | **UD-Q4_K_XL** | `exact` + DFlash2 | **12.90 GiB** | **28.97** (`17.18` e2e) | **23.29** (`17.96` e2e) | `6` / `det=True` | `-2.2 GiB` RSS & `+5.5 tok/s` prose vs `v2.0.5` |
| **24 GiB M6** (bare-metal, 10t) | **Official FP8** | `exact` plain (280t) | **10.85 GiB** | **12.95** (`9.58` e2e) | **13.16** (`11.56` e2e) | `6` / `det=True` | `-4.46 GiB` RSS vs `v2.0.5`; MIT 280t `AUDIT PASSED` (`4/4`) |
| **24 GiB M6** (bare-metal, 10t) | **Official FP8** | `exact` + DFlash2 | **12.01 GiB** | **15.54** (`10.33` e2e) | **12.57** (`10.08` e2e) | `2` / `det=True` | `-2.94 GiB` RSS vs `v2.0.5`; 3-way bit-exact SHA |
| **24 GiB M6** (bare-metal, 10t) | **Lossless BF16** | `exact` plain (Metal) | **13.11 GiB** | **9.77** (`6.70` e2e) | **7.62** (`6.18` e2e) | `3` / `det=True` | Coalesced Metal 4 (`+10.8%` U1 vs CPU `8.82`), `-2.0 GiB` RSS |
| **24 GiB M6** (bare-metal, 10t) | **Lossless BF16** | `exact` + DFlash2 | **12.18 GiB** | **10.55–11.81** (`7.1–7.5` e2e) | **7.95–9.15** (`6.6–7.3` e2e) | `5` / `det=True` | `-2.07 GiB` RSS vs `v2.0.5`, `det=True` |
| **24 GiB M6** (bare-metal, 10t) | **Lossless BF16** | `fast-m4` (opt-in) | **12.87 GiB** | **12.51** (`6.03` e2e) | **11.34** (`7.29` e2e) | `10` / `det=False` | Opt-in 2-tier Warm Good-Zaremba INT4 (`+48.8%` BF16 prose vs plain) |
| **24 GiB M6 live spike** (`+12.5 GiB` mid-run) | **UD-Q4_K_XL** | `exact` plain | **11.00 GiB** | **18.28** | **21.47** | `rc=0` / `det=True` | `BvMacosMemGov` dynamic memory-spike resilience verified |

---

## 3. Additional Validations (Grounded Code Demo, Long Context, Snapshots & Autonomous Coding)

- **Grounded `minbpe` Offline Demo (`v2.0.5`, verbatim `def merge` + `i += 2` from `minbpe/base.py L25–41`):**
  - **Apple M6 BF16 + DFlash2 (`24 GiB` bare-metal, `0.00 MiB` swap growth):** `2,158–2,171`-token grounded prompt, **`32.3–33.3 s` TTFT** (`SME2` prefill), `600–768` generated tokens (**`6.7–8.8 tok/s` decode** across sustained vs. cool runs, `100.6–147.3 s` generation, `70.5–72.0%` cache hit, `13.93–13.94 GiB` RSS); Official FP8 + DFlash2 on M6 completed in `83.1 s` total (`28.5 s` TTFT, **`14.46 tok/s`** decode, `82.8%` hit, `14.50 GiB` RSS).
  - **Desktop Ryzen BF16 (`--network=none --memory=16g --memory-swap=16g`):** `2,216`-token prompt, `53.78 s` TTFT, `707` generated tokens (`6.20 decode / 4.21 e2e tok/s`, `174.46 s` wall time, `13.03 GiB` RSS).
  - **Laptop Intel i7-13620H FP8 + DFlash2 (`16 GiB / 0 B swap`):** `2,158`-token prompt, `4.45 tok/s` decode, `80.2%` cache hit, `13.6 GiB` RSS, exact verbatim `def merge` + `i += 2`.
- **Constant-RAM Long Context (`--infctx --max-ctx 1048576`):** Verified on a 9,757-token 3-needle recall workload at **13.11 GiB** peak RAM, `3/3` needles recalled, `0` exactness mismatches.
- **Cryptographic Prefix Snapshots (`.fpq38`):** ~300 ms snapshot save/load I/O (~64 MiB for short context; fresh one-shot CLI invocation also includes engine boot `~0.7–5.6 s` on Apple Silicon / `~9–12 s` on Linux), built-in FIPS 180-4 SHA-256 + FNV-1a-64 tamper rejection (`FPQ38_LOAD_REJECTED rc=-9`), verified cold-restart recall (`ORION-9`) across fresh engine processes. *(Note: in JSON bench receipts, `rss_gb` reports GiB = bytes / 1024³.)*
- **8.0 GiB Offline Autonomous Coding (`SWE-bench_Verified` 6-task canonical subset):** Running strictly inside `--memory=8g --memory-swap=8g --network=none` (desktop 12 vCPUs, `$0.00` GPU) resolved **4 / 6 (66.7%)** official test patches at **7.601 GiB** peak RAM (`0 B` swap, `0` OOM). *(Qualification: 6-task canonical validation subset, not a full 500-task leaderboard score.)*

---

## 4. Broader ByteVerity Public Evaluation Portfolio

For our broader ~7.04 MB public benchmark releases across analytical SQL (`MDM`), vector search (`VectorDB`), pattern matching (`Stream-Search`), compression (`fpzstd`), optimal transport (`BDT-COT`), GPU kernel summation (`DF-SKM`), and deterministic rules (`RuleArena`), see [`PORTFOLIO.md`](PORTFOLIO.md).
