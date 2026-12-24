# Benchmarks & Reproducible Evidence — ByteVerity `bv-qwen4` (v2.0.4)

All throughput and memory figures below were collected locally, **CPU-only, zero GPU, zero cloud calls**, inside strict Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` scopes/containers (`0 B` OS swap, `0` OOM kills).

---

## 1. Test Hosts & Methodology

| Parameter | Desktop Workstation ("Primary") | Consumer AVX2-Only Laptop ("Laptop") |
|---|---|---|
| CPU | AMD Ryzen 9 9950X3D2 | Intel Core i7-13620H |
| Threads used | 12 physical cores (`OMP_NUM_THREADS=12`) | 8 physical cores (`OMP_NUM_THREADS=8`) |
| Binary ISA | **`ZMM=0`** (strictly AVX2/FMA/F16C, zero AVX-512) | **`ZMM=0`** (CPU has no AVX-512 hardware) |
| Storage | Local PCIe NVMe SSD (`O_DIRECT`) | Local consumer NVMe SSD (`O_DIRECT`) |
| Memory enforcement | Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` | Linux cgroup v2 `MemoryMax` + `MemorySwapMax=0` |
| Determinism mode | Default `--profile exact` (`0-ULP` same-host determinism) unless noted | Default `--profile exact` (`0-ULP` same-host determinism) unless noted |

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

*Observation on DFlash2 draft:* Attaching the optional Apache-2.0 `RadixArk/Qwen4-35B-A3B-Dflash2` draft improves structured code decode by **+36–52%** with identical same-host output SHA-256 (`--profile exact`), while open-ended prose (`U4`) can be ~8–15% faster without draft because speculative acceptance is lower on prose.

*Observation on cross-CPU determinism:* Under default `--profile exact`, outputs are **100% bit-exact (`0-ULP`) on the same CPU** across RAM caps (`8G == 12G == 16G`), speculative decoding (`plain == DFlash2`), I/O backends (`io_uring == pread`), and cold `.fpq38` snapshot restores. Across different CPU vendors and thread counts (AMD Zen 5 12t vs. Intel Raptor Lake 8t), BF16 `U1` code outputs matched bit-for-bit (`559ed5cd773c`), while longer open-ended prose (`U4`) and Q4 runs can diverge in output hash due to hardware FMA/reduction ordering differences while still passing all functional checks.

### 2.2 Official Apache-2.0 FP8 (`Qwen/Qwen4-35B-A3B-FP8`, `~87 GiB` total disk = `56 GiB` repo + `31 GiB` pack, zero re-quantization)

| Host | RAM Cap | Draft (`DFlash2`) | Peak RAM | `U1` Code Decode / E2E (`TTFT`) | `U4` Prose Decode / E2E (`TTFT`) | Parity |
|---|---:|:---:|---:|---|---|---|
| Desktop (9950X3D2, 12t) | 16 GiB | **No (plain)** | 14.31 GiB | **13.22** / — | — | Same-host baseline exact SHA-256 |
| Desktop (9950X3D2, 12t) | 16 GiB | **Yes (`0.74 GiB`)** | 14.55 GiB | **19.53–20.11** / **13.24** (`2.70 s`) | **11.55** / **10.49** (`2.53 s`) | Same-host `0-ULP` identical to plain |

### 2.3 UD-Q4_K_XL GGUF (`unsloth/Qwen4-35B-A3B-GGUF`, `~55 GiB` total disk = `34 GiB` GGUF + `21 GiB` pack, 8–16 GiB RAM)

| Host | RAM Cap | Profile | Peak RAM | `U1` Code Decode / E2E (`TTFT`) | `U4` Prose Decode / E2E (`TTFT`) | Notes |
|---|---:|---|---:|---|---|---|
| Laptop (i7-13620H, 8t) | 16 GiB | `exact` (default) | 14.11 GiB | **12.98** / **8.21** (`4.53 s`) | **7.01** / **6.44** (`3.72 s`) | `10/10` pass; `io_uring == pread` `0-ULP` |
| Laptop (i7-13620H, 8t) | 16 GiB | `fast` (opt-in) | 14.02 GiB | **14.08** / **9.12** (`4.18 s`) | **7.54** / **6.92** (`3.60 s`) | Explicitly badged bounded-error |
| Laptop (i7-13620H, 8t) | **12 GiB** | `exact` (default) | 9.99 GiB | **10.92** / **6.99** (`5.10 s`) | **5.95** / **5.42** (`4.73 s`) | Same-host `0-ULP` identical to 16 GiB |
| Desktop (9950X3D2, 12t) | 16 GiB | `exact` (default) | 13.98 GiB | **32.01** / **21.93** (`1.56 s`) | **18.92** / **17.37** (`1.36 s`) | `10/10` pass, same-host bit-exact |
| Desktop (9950X3D2, 12t) | 16 GiB | `fast` (opt-in) | 13.92 GiB | **37.58** / **25.49** (`1.36 s`) | **21.12** / **19.52** (`1.13 s`) | Explicitly badged bounded-error |
| Desktop (9950X3D2, 12t) | **8 GiB** | `exact` (default) | 6.40 GiB | **21.33** / **14.77** (`2.27 s`) | **11.57** / **10.64** (`2.21 s`) | Same-host `0-ULP` identical to 16 GiB |

### 2.4 Head-to-Head vs. `llama.cpp 1.2.0-dev` (Same Consumer Laptop, `16 GiB / 0 B Swap`)

On the identical Intel Core i7-13620H laptop (`MemoryMax=16G`, `MemorySwapMax=0`, same `Qwen4-35B-A3B-UD-Q4_K_XL` GGUF files):
- **`llama.cpp 1.2.0-dev` (`-lm none`):** Killed by Linux OOM killer in **26.2 s** (`oom_kill=1`).
- **`llama.cpp 1.2.0-dev` (default `mmap`):** Page-cache thrashing inside the 16 GiB cap; timed out at **240.4 s** before completing `U1_code_merge`.
- **ByteVerity `bv-qwen4` (`--profile exact`):** Completed `U1_code_merge` at **12.98 decode / 8.21 e2e tok/s** (`14.11 GiB` peak RAM, `0 B` swap, `0` OOM, `7/7` Python tests passed).

---

## 3. Additional Validations (Grounded Code Demo, Long Context, Snapshots & Autonomous Coding)

- **Grounded `minbpe` BF16 Offline Demo (`--network=none --memory=16g --memory-swap=16g`):** On a 2,216-token grounded source prompt (`minbpe/base.py`), recorded `53.78 s` TTFT, `707` generated tokens (`6.20 decode / 4.21 e2e tok/s`, `174.46 s` total wall time, `13.03 GiB` RSS), citing exact `get_stats` / `merge` code and `[256, 256, 97]`.
- **Constant-RAM Long Context (`--infctx --max-ctx 1048576`):** Verified on a 9,757-token 3-needle recall workload at **13.11 GiB** peak RAM, `3/3` needles recalled, `0` exactness mismatches.
- **Cryptographic Prefix Snapshots (`.fpq38`):** ~300 ms save/load (~64 MiB for short context), built-in SHA-256 tamper rejection, verified cold-restart recall across fresh engine processes.
- **8.0 GiB Offline Autonomous Coding (`SWE-bench_Verified` 6-task canonical subset):** Running strictly inside `--memory=8g --memory-swap=8g --network=none` (desktop 12 vCPUs, `$0.00` GPU) resolved **4 / 6 (66.7%)** official test patches at **7.601 GiB** peak RAM (`0 B` swap, `0` OOM). *(Qualification: 6-task canonical validation subset, not a full 500-task leaderboard score.)*

---

## 4. Broader ByteVerity Public Evaluation Portfolio

For our broader ~7.04 MB public benchmark releases across analytical SQL (`MDM`), vector search (`VectorDB`), pattern matching (`Stream-Search`), compression (`fpzstd`), optimal transport (`BDT-COT`), GPU kernel summation (`DF-SKM`), and deterministic rules (`RuleArena`), see [`PORTFOLIO.md`](PORTFOLIO.md).
